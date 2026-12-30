#include "DeviceManager.h"

#include "hub/HubLink.h"

#include <QJsonArray>
#include <QStringList>
#include <QUuid>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <utility>

namespace lumen {

using namespace lifx;

namespace {

quint16 toWord(double fraction) { return static_cast<quint16>(std::lround(std::clamp(fraction, 0.0, 1.0) * 65535)); }

// Bulbs quantise what they're sent, so "the colour we asked for" means within a tolerance.
bool sameColor(const Hsbk &want, const Hsbk &got, bool hasColor, int permille, int kelvinTolerance)
{
    const int kTolerance = 65535 * permille / 1000;
    const auto near = [kTolerance](int a, int b) { return std::abs(a - b) <= kTolerance; };
    if (!near(want.brightness, got.brightness) || std::abs(want.kelvin - got.kelvin) > kelvinTolerance)
        return false;
    if (!hasColor || want.saturation <= kTolerance)
        return true;   // hue means nothing on white-only bulbs or at zero saturation
    const int hueGap = std::abs(want.hue - got.hue);
    return near(want.saturation, got.saturation) && std::min(hueGap, 65536 - hueGap) <= kTolerance;
}

int slot(Device::Attribute a) { return static_cast<int>(a); }

// A colour as Lumen Hub publishes it (degrees and fractions) on LIFX's scale.
Hsbk hubHsbk(float hue, float saturation, float brightness, int kelvin)
{
    return Hsbk{ static_cast<quint16>(std::lround(double(hue) * 65536.0 / 360.0) & 0xFFFF), toWord(saturation),
                 toWord(brightness), static_cast<quint16>(std::clamp(kelvin, 1500, 9000)) };
}

// The hub's id for a LIFX light: "lifx-" and its serial in hex.
QString hubId(const Serial &serial)
{
    return QStringLiteral("lifx-") + QString::fromLatin1(QByteArray(reinterpret_cast<const char *>(serial.data()), 6).toHex());
}

MessageType setMessage(Device::Attribute a)
{
    switch (a) {
    case Device::Attribute::Power: return MessageType::LightSetPower;
    case Device::Attribute::Color: return MessageType::LightSetColor;
    case Device::Attribute::Group: return MessageType::SetGroup;
    default: return MessageType::SetLabel;
    }
}
}

DeviceManager::DeviceManager(LanClient *client, Discovery *discovery, Config *config, QObject *parent)
    : QObject(parent)
    , m_client(client)
    , m_discovery(discovery)
    , m_config(config ? config : new Config(false, this))
{
    applyConfig();
    connect(m_config, &Config::changed, this, &DeviceManager::applyConfig);
    m_clock.start();
    m_pollTimer.setInterval(250);
    connect(&m_pollTimer, &QTimer::timeout, this, &DeviceManager::pollTick);   // polls only with setLanDirect

    connect(m_discovery, &Discovery::deviceSeen, this, &DeviceManager::onDeviceSeen);
    connect(m_client, &LanClient::packetReceived, this,
            [this](const Packet &packet, const QHostAddress &, quint16) { onPacket(packet); });
}

Device *DeviceManager::find(const QString &serial) const
{
    return m_devices.value(serial.toLower());
}

void DeviceManager::onDeviceSeen(const Serial &serial, const Endpoint &endpoint)
{
    const QString key = serialToString(serial);
    if (Device *existing = m_devices.value(key)) {
        if (!(existing->m_endpoint == endpoint)) {
            existing->m_endpoint = endpoint;   // DHCP gave it a new address
            emit existing->changed();
        }
        markResponsive(existing);
        return;
    }

    auto *device = new Device(serial, endpoint, this);
    m_devices.insert(key, device);
    m_ordered.append(device);
    emit deviceAdded(device);
    emit countChanged();
    queryAll(device);
}

// Any traffic from a device proves it is alive, including replies to other clients' broadcasts.
// State addressed to us is applied whichever request asked for it.
void DeviceManager::onPacket(const Packet &packet)
{
    Device *device = m_devices.value(serialToString(packet.header.target));
    if (!device)
        return;
    device->m_lastSeen = QDateTime::currentDateTime();
    if (packet.header.source == m_client->source())
        applyState(device, packet);
}

// The only place Device state is written from the network.
void DeviceManager::applyState(Device *d, const Packet &packet)
{
    const QByteArray &p = packet.payload;
    switch (static_cast<MessageType>(packet.header.type)) {
    case MessageType::LightState:
        if (const auto s = decodeLightState(p)) {
            d->m_color = s->color;
            d->m_powered = s->powered;
            d->m_label = s->label;
        }
        break;
    case MessageType::StatePower:
    case MessageType::LightStatePower:
        if (const auto on = decodePowerLevel(p))
            d->m_powered = *on;
        break;
    case MessageType::StateLabel:
        if (const auto label = decodeLabel(p))
            d->m_label = *label;
        break;
    case MessageType::StateGroup:
        if (const auto m = decodeMembership(p)) {
            d->m_group = *m;
            d->m_groupKnown = true;
        }
        break;
    case MessageType::StateLocation:
        if (const auto m = decodeMembership(p))
            d->m_location = *m;
        break;
    case MessageType::StateVersion:
        if (const auto v = decodeVersion(p)) {
            d->m_product = lookupProduct(v->vendor, v->product);
            compareFirmware(d->m_product.pid);
        }
        break;
    case MessageType::StateHostFirmware:
        if (const auto f = decodeHostFirmware(p)) {
            d->m_firmware = QStringLiteral("%1.%2").arg(f->major).arg(f->minor, 2, 10, QLatin1Char('0'));
            d->m_firmwareVersion = quint32(f->major) << 16 | f->minor;
            d->m_firmwareBuild = QDateTime::fromMSecsSinceEpoch(qint64(f->build / 1'000'000));
            compareFirmware(d->m_product.pid);
        }
        break;
    case MessageType::StateInfo:
        if (const auto i = decodeInfo(p)) {
            d->m_uptimeMs = qint64(i->uptime / 1'000'000);
            d->m_uptimeSampledAt = QDateTime::currentDateTime();
        }
        break;
    case MessageType::StateWifiInfo:
        if (const auto rssi = decodeWifiRssi(p))
            d->m_rssi = *rssi;
        break;
    default:
        return;
    }

    markResponsive(d);
    settleConfirmed(d);
    emit d->changed();
}

// Requests the device now reports as done. A State that differs may be a reply that was already in
// flight before the Set, so a mismatch is left for the delivery loop's read-back to judge.
void DeviceManager::settleConfirmed(Device *d)
{
    const auto confirm = [this, d](auto &desired, bool matches) {
        if (desired && matches) {
            desired.reset();
            emit requestSettled(d, true);
        }
    };
    confirm(d->m_desiredPower, d->m_desiredPower == d->m_powered);
    confirm(d->m_desiredColor, d->m_desiredColor && sameColor(*d->m_desiredColor, d->m_color, d->supportsColor(),
                                                              m_config->value(Config::ColorTolerancePermille),
                                                              m_config->value(Config::KelvinTolerance)));
    confirm(d->m_desiredLabel, d->m_desiredLabel == d->m_label);
    confirm(d->m_desiredGroup, d->m_desiredGroup && d->m_desiredGroup->id == d->m_group.id);
}

void DeviceManager::query(Device *device, MessageType type, LanClient::ReplyHandler onReply,
                          LanClient::FailureHandler onFailure)
{
    LanClient::Request request;
    request.target = device->m_serial;
    request.endpoint = device->m_endpoint;
    request.type = +type;
    request.await = LanClient::Await::Response;
    request.timeoutMs = m_config->value(Config::ReplyTimeoutMs);
    request.retries = m_config->value(Config::ReadRetries);
    request.onReply = std::move(onReply);
    request.onFailure = std::move(onFailure);
    m_client->send(std::move(request));
}

void DeviceManager::queryAll(Device *d)
{
    query(d, MessageType::GetVersion);
    query(d, MessageType::GetHostFirmware);
    query(d, MessageType::GetGroup);
    query(d, MessageType::GetLocation);
    queryLight(d);
    d->m_lastWifiPoll = m_clock.elapsed();
    query(d, MessageType::GetWifiInfo);
    query(d, MessageType::GetInfo);
}

void DeviceManager::queryLight(Device *d)
{
    d->m_lastPolled = m_clock.elapsed();
    // A remembered light that hasn't answered yet is probably without power, not unreliable.
    query(d, MessageType::LightGet, [d](const Packet &) { ++d->m_pollsAnswered; },
          [this, d] {
              if (!d->m_remembered)
                  ++d->m_pollsMissed;
              markMissed(d);
          });
}

void DeviceManager::pollTick()
{
    const qint64 now = m_clock.elapsed();
    for (Device *d : std::as_const(m_ordered)) {
        if (now - d->m_lastPolled >= m_config->value(Config::PollIntervalMs))
            queryLight(d);
        if (d->m_online && now - d->m_lastWifiPoll >= m_config->value(Config::WifiPollIntervalMs)) {
            d->m_lastWifiPoll = now;
            query(d, MessageType::GetWifiInfo);
            query(d, MessageType::GetInfo);
        }
    }
}

// Flags devices running older firmware than another device of the same product.
void DeviceManager::compareFirmware(quint32 productId)
{
    if (!productId)
        return;
    const Device *newest = nullptr;
    for (const Device *d : std::as_const(m_ordered)) {
        if (d->m_product.pid == productId && d->m_firmwareVersion && (!newest || d->m_firmwareVersion > newest->m_firmwareVersion))
            newest = d;
    }
    if (!newest)
        return;
    for (Device *d : std::as_const(m_ordered)) {
        if (d->m_product.pid != productId || !d->m_firmwareVersion)
            continue;
        const QString value = d->m_firmwareVersion < newest->m_firmwareVersion ? newest->m_firmware : QString();
        if (d->m_newestFirmware != value) {
            d->m_newestFirmware = value;
            emit d->changed();
        }
    }
}

void DeviceManager::markResponsive(Device *d)
{
    d->m_missedPolls = 0;
    d->m_lastSeen = QDateTime::currentDateTime();
    if (!d->m_online) {
        d->m_online = true;
        // Back from an earlier run: its name, room and firmware may have changed meanwhile.
        if (std::exchange(d->m_remembered, false))
            queryAll(d);
        emit d->changed();
    }
}

void DeviceManager::applyConfig()
{
    m_client->setMinInterval(m_config->value(Config::MinMessageGapMs));
    m_discovery->setInterval(m_config->value(Config::DiscoveryIntervalMs));
    m_discovery->setSweepRate(m_config->value(Config::SweepHostsPerSecond));
    m_discovery->setSweepMaxHosts(m_config->value(Config::SweepMaxHosts));
}

void DeviceManager::markMissed(Device *d)
{
    if (++d->m_missedPolls >= m_config->value(Config::OfflineAfterMisses) && d->m_online) {
        d->m_online = false;
        emit d->changed();
    }
}

void DeviceManager::setPower(const QString &serial, bool on, int durationMs, const Qos &qos)
{
    Device *d = find(serial);
    if (!d)
        return;
    d->m_desiredPower = on;
    startWrite(d, Attribute::Power, fade(durationMs), qos);
}

void DeviceManager::setColor(const QString &serial, double hue, double saturation, double brightness,
                             int kelvin, int durationMs, const Qos &qos)
{
    Device *d = find(serial);
    if (!d)
        return;

    // Ask only for what the bulb can show, or a Reliable request could never be confirmed.
    if (d->m_product.known)
        kelvin = std::clamp(kelvin, d->m_product.kelvinMin, d->m_product.kelvinMax);
    const double wrapped = std::fmod(std::fmod(hue, 360.0) + 360.0, 360.0);
    d->m_desiredColor = Hsbk{ static_cast<quint16>(std::lround(wrapped / 360.0 * 65535) % 65536), toWord(saturation),
                              toWord(brightness), static_cast<quint16>(std::clamp(kelvin, 1500, 9000)) };
    startWrite(d, Attribute::Color, fade(durationMs), qos);
}

void DeviceManager::setLabel(const QString &serial, const QString &label, const Qos &qos)
{
    Device *d = find(serial);
    if (!d)
        return;
    // Compare against what fits in the label field, which is what the device will report.
    d->m_desiredLabel = decodeLabel(encodeLabel(label)).value_or(label);
    startWrite(d, Attribute::Label, 0, qos);
}

void DeviceManager::writeColor(Device *d, Hsbk color, bool preview)
{
    if (d->m_product.known)
        color.kelvin = static_cast<quint16>(std::clamp(int(color.kelvin), d->m_product.kelvinMin, d->m_product.kelvinMax));
    d->m_desiredColor = color;
    startWrite(d, Attribute::Color, preview ? m_config->value(Config::PreviewFadeMs) : fade(-1),
               preview ? Qos::bestEffort() : reliable());
}

void DeviceManager::setBrightness(const QString &serial, double brightness, bool preview)
{
    if (Device *d = find(serial)) {
        Hsbk c = d->targetHsbk();
        c.brightness = toWord(brightness);
        writeColor(d, c, preview);
    }
}

void DeviceManager::setWhite(const QString &serial, int kelvin, bool preview)
{
    if (Device *d = find(serial)) {
        Hsbk c = d->targetHsbk();
        c.saturation = 0;
        c.kelvin = static_cast<quint16>(std::clamp(kelvin, 1500, 9000));
        writeColor(d, c, preview);
    }
}

void DeviceManager::setHueSaturation(const QString &serial, double hue, double saturation, bool preview)
{
    if (Device *d = find(serial)) {
        Hsbk c = d->targetHsbk();
        const double wrapped = std::fmod(std::fmod(hue, 360.0) + 360.0, 360.0);
        c.hue = static_cast<quint16>(std::lround(wrapped / 360.0 * 65535) % 65536);
        c.saturation = toWord(saturation);
        writeColor(d, c, preview);
    }
}

QList<Device *> DeviceManager::groupMembers(const QString &groupId) const
{
    QList<Device *> members;
    for (Device *d : m_ordered) {
        if (d->m_online && d->roomKey() == groupId)
            members << d;
    }
    return members;
}

void DeviceManager::setGroupPower(const QString &groupId, bool on)
{
    for (Device *d : groupMembers(groupId))
        setPower(d->serialString(), on);
}

void DeviceManager::setAllPower(bool on)
{
    for (Device *d : std::as_const(m_ordered)) {
        if (d->m_online && d->targetPowered() != on)
            setPower(d->serialString(), on);
    }
}

void DeviceManager::setGroupBrightness(const QString &groupId, double brightness, bool preview)
{
    const QList<Device *> members = groupMembers(groupId);
    const bool anyOn = std::any_of(members.begin(), members.end(), [](Device *d) { return d->targetPowered(); });
    for (Device *d : members) {
        if (!anyOn && !preview)
            setPower(d->serialString(), true);
        if (d->targetPowered() || !anyOn)
            setBrightness(d->serialString(), brightness, preview);
    }
}

void DeviceManager::refresh(const QString &serial)
{
    if (Device *d = find(serial))
        queryAll(d);
}

void DeviceManager::setGroup(const QString &serial, const QString &groupId, const QString &groupLabel)
{
    Device *d = find(serial);
    const QByteArray id = QByteArray::fromHex(groupId.toLatin1());
    if (!d || id.size() != 16)
        return;
    // updated_at decides which label wins when devices disagree, so stamp it now.
    d->m_desiredGroup = Membership{ id, groupLabel, quint64(QDateTime::currentMSecsSinceEpoch()) * 1'000'000 };
    startWrite(d, Attribute::Group, 0, reliable());
}

void DeviceManager::forget(const QString &serial)
{
    Device *d = m_devices.take(serial.toLower());
    if (!d)
        return;
    m_ordered.removeOne(d);
    m_client->cancel(d->m_serial);   // its handlers hold this Device
    emit deviceRemoved(d);
    emit countChanged();
    d->deleteLater();
}

QJsonObject DeviceManager::record(const Device *d)
{
    const auto membership = [](const Membership &m) {
        return QJsonObject{ { QStringLiteral("id"), QString::fromLatin1(m.id.toHex()) }, { QStringLiteral("label"), m.label },
                            { QStringLiteral("updatedAt"), QString::number(m.updatedAt) } };
    };
    QJsonObject o{ { QStringLiteral("serial"), d->serialString() },
                   { QStringLiteral("address"), d->address() },
                   { QStringLiteral("port"), d->port() },
                   { QStringLiteral("label"), d->m_label },
                   { QStringLiteral("location"), membership(d->m_location) },
                   { QStringLiteral("vendor"), qint64(d->m_product.vendor) },
                   { QStringLiteral("product"), qint64(d->m_product.pid) },
                   { QStringLiteral("firmware"), d->m_firmware },
                   { QStringLiteral("firmwareVersion"), qint64(d->m_firmwareVersion) },
                   { QStringLiteral("on"), d->m_powered },
                   { QStringLiteral("hsbk"), QJsonArray{ d->m_color.hue, d->m_color.saturation, d->m_color.brightness, d->m_color.kelvin } },
                   // To the minute: saved records then change only when something worth saving does.
                   { QStringLiteral("lastSeen"), d->m_lastSeen.isValid()
                         ? QDateTime::fromSecsSinceEpoch(d->m_lastSeen.toSecsSinceEpoch() / 60 * 60).toString(Qt::ISODate)
                         : QString() } };
    if (d->m_groupKnown)
        o.insert(QStringLiteral("group"), membership(d->m_group));
    return o;
}

void DeviceManager::restore(const QJsonObject &o)
{
    const auto serial = serialFromString(o.value(QStringLiteral("serial")).toString());
    const QHostAddress address(o.value(QStringLiteral("address")).toString());
    if (!serial || address.isNull() || m_devices.contains(serialToString(*serial)))
        return;
    const auto membership = [](const QJsonValue &v) {
        const QJsonObject m = v.toObject();
        return Membership{ QByteArray::fromHex(m.value(QStringLiteral("id")).toString().toLatin1()),
                           m.value(QStringLiteral("label")).toString(),
                           m.value(QStringLiteral("updatedAt")).toString().toULongLong() };
    };

    auto *d = new Device(*serial, Endpoint{ address, quint16(o.value(QStringLiteral("port")).toInt(kDefaultPort)) }, this);
    d->m_online = false;
    d->m_remembered = true;
    d->m_missedPolls = m_config->value(Config::OfflineAfterMisses);
    d->m_label = o.value(QStringLiteral("label")).toString();
    if (o.contains(QStringLiteral("group"))) {
        d->m_group = membership(o.value(QStringLiteral("group")));
        d->m_groupKnown = true;
    }
    d->m_location = membership(o.value(QStringLiteral("location")));
    if (const auto pid = quint32(o.value(QStringLiteral("product")).toInteger()))
        d->m_product = lookupProduct(quint32(o.value(QStringLiteral("vendor")).toInteger()), pid);
    d->m_firmware = o.value(QStringLiteral("firmware")).toString();
    d->m_firmwareVersion = quint32(o.value(QStringLiteral("firmwareVersion")).toInteger());
    d->m_powered = o.value(QStringLiteral("on")).toBool();
    const QJsonArray hsbk = o.value(QStringLiteral("hsbk")).toArray();
    d->m_color = Hsbk{ quint16(hsbk.at(0).toInt()), quint16(hsbk.at(1).toInt()), quint16(hsbk.at(2).toInt()),
                       quint16(hsbk.at(3).toInt(3500)) };
    d->m_lastSeen = QDateTime::fromString(o.value(QStringLiteral("lastSeen")).toString(), Qt::ISODate);

    m_devices.insert(d->serialString(), d);
    m_ordered.append(d);
    emit deviceAdded(d);
    emit countChanged();
    compareFirmware(d->m_product.pid);
}

void DeviceManager::setPowerFor(const QStringList &serials, bool on)
{
    for (const QString &serial : serials)
        setPower(serial, on);
}

void DeviceManager::setBrightnessFor(const QStringList &serials, double brightness, bool preview)
{
    for (const QString &serial : serials)
        setBrightness(serial, brightness, preview);
}

void DeviceManager::setWhiteFor(const QStringList &serials, int kelvin, bool preview)
{
    for (const QString &serial : serials)
        setWhite(serial, kelvin, preview);
}

void DeviceManager::setHueSaturationFor(const QStringList &serials, double hue, double saturation, bool preview)
{
    for (const QString &serial : serials)
        setHueSaturation(serial, hue, saturation, preview);
}

void DeviceManager::copyLight(const QString &from, const QStringList &to)
{
    const Device *source = find(from);
    if (!source)
        return;
    const Hsbk c = source->targetHsbk();
    const bool on = source->targetPowered();
    for (const QString &serial : to) {
        Device *d = find(serial);
        if (!d || d == source)
            continue;
        // Colour first, instantly if the target is off, so it never shows its old colour.
        setColor(serial, c.hue / 65535.0 * 360.0, c.saturation / 65535.0, c.brightness / 65535.0, c.kelvin,
                 d->targetPowered() ? -1 : 0, reliable());
        setPower(serial, on, -1, reliable());
    }
}

QString DeviceManager::newGroupId()
{
    return QString::fromLatin1(QUuid::createUuid().toRfc4122().toHex());
}

void DeviceManager::identify(const QString &serial)
{
    Device *d = find(serial);
    if (!d)
        return;
    // Pulse towards dark on a bright light and towards full on a dim one, so it's visible either way.
    WaveformRequest w;
    w.color = d->m_color;
    w.color.brightness = d->m_color.brightness > 32768 ? 0 : 65535;
    w.periodMs = quint32(m_config->value(Config::IdentifyPeriodMs));
    w.cycles = float(m_config->value(Config::IdentifyCycles));

    LanClient::Request request;
    request.target = d->m_serial;
    request.endpoint = d->m_endpoint;
    request.type = +MessageType::LightSetWaveform;
    request.payload = encodeSetWaveform(w);
    request.await = LanClient::Await::Ack;
    request.timeoutMs = m_config->value(Config::ReplyTimeoutMs);
    request.retries = m_config->value(Config::SetAckRetries);
    request.onReply = [this, d](const Packet &) { markResponsive(d); };
    m_client->send(std::move(request));
}

void DeviceManager::reboot(const QString &serial)
{
    Device *d = find(serial);
    if (!d)
        return;
    LanClient::Request request;
    request.target = d->m_serial;
    request.endpoint = d->m_endpoint;
    request.type = +MessageType::SetReboot;
    request.await = LanClient::Await::Ack;
    request.timeoutMs = m_config->value(Config::ReplyTimeoutMs);
    request.retries = m_config->value(Config::SetAckRetries);
    m_client->send(std::move(request));
}

QVariantList DeviceManager::rawMessages() const
{
    QVariantList out;
    for (MessageType t : { MessageType::LightGet, MessageType::GetService, MessageType::GetHostFirmware,
                           MessageType::GetWifiInfo, MessageType::GetInfo, MessageType::GetLabel,
                           MessageType::GetVersion, MessageType::GetLocation, MessageType::GetGroup,
                           MessageType::LightGetPower, MessageType::EchoRequest }) {
        out << QVariantMap{ { QStringLiteral("type"), +t }, { QStringLiteral("name"), messageName(+t) } };
    }
    return out;
}

void DeviceManager::sendRaw(const QString &serial, int type)
{
    Device *d = find(serial);
    if (!d || !expectedReply(quint16(type)))
        return;
    LanClient::Request request;
    request.target = d->m_serial;
    request.endpoint = d->m_endpoint;
    request.type = quint16(type);
    if (type == +MessageType::EchoRequest)
        request.payload = QByteArray("lumen workbench echo").leftJustified(64, '\0');
    request.timeoutMs = m_config->value(Config::ReplyTimeoutMs);
    request.retries = m_config->value(Config::ReadRetries);
    request.onReply = [this, d](const Packet &) { markResponsive(d); };
    m_client->send(std::move(request));
}

void DeviceManager::startWrite(Device *d, Attribute a, int durationMs, const Qos &qos)
{
    Device::Write &w = d->m_writes[slot(a)];
    w.id = ++m_nextWriteId;
    w.qos = qos;
    w.deadline = m_clock.elapsed() + qos.deadlineMs;
    w.durationMs = durationMs;
    d->m_lastFailure.clear();

    // Through Lumen Hub: it delivers the change and publishes it as pending, then settled or failed.
    // Until its target arrives, the change shows as pending here; if none does in time, let it go.
    const bool hubAttribute = (a == Attribute::Power || a == Attribute::Color);
    if (m_viaHub && hubAttribute && sendToHub(d, a, durationMs)) {
        if (qos.reliability == Qos::Reliability::BestEffort) {
            clearDesired(d, a);
        } else {
            const int id = w.id;
            QTimer::singleShot(qos.deadlineMs, d, [this, d, a, id] {
                if (stillWanted(d, a, id)) {
                    clearDesired(d, a);
                    emit d->changed();
                }
            });
        }
        emit d->changed();
        return;
    }

    // DDS or nothing: without the hub, power and colour aren't sent to the light directly.
    if (hubAttribute && !m_lanDirect) {
        d->m_lastFailure = tr("Not connected to Lumen Hub");
        clearDesired(d, a);
        emit d->changed();
        emit requestSettled(d, false);
        return;
    }

    if (qos.reliability == Qos::Reliability::BestEffort) {
        // Fire and forget: nothing pending, so the UI keeps showing what the device last reported.
        LanClient::Request request;
        request.target = d->m_serial;
        request.endpoint = d->m_endpoint;
        request.type = +setMessage(a);
        request.payload = setPayload(d, a, durationMs);
        request.await = LanClient::Await::Nothing;
        m_client->send(std::move(request));
        clearDesired(d, a);
        emit d->changed();
        return;
    }

    emit d->changed();
    attempt(d, a, w.id);
}

// The request is still the newest for its attribute and the device hasn't confirmed it yet.
bool DeviceManager::stillWanted(const Device *d, Attribute a, int id) const
{
    if (d->m_writes[slot(a)].id != id)
        return false;
    switch (a) {
    case Attribute::Power: return d->m_desiredPower.has_value();
    case Attribute::Color: return d->m_desiredColor.has_value();
    case Attribute::Label: return d->m_desiredLabel.has_value();
    case Attribute::Group: return d->m_desiredGroup.has_value();
    case Attribute::Count: break;
    }
    return false;
}

QByteArray DeviceManager::setPayload(const Device *d, Attribute a, int durationMs) const
{
    switch (a) {
    case Attribute::Power: return encodeLightSetPower(d->m_desiredPower.value_or(d->m_powered), quint32(durationMs));
    case Attribute::Color: return encodeSetColor(d->m_desiredColor.value_or(d->m_color), quint32(durationMs));
    case Attribute::Label: return encodeLabel(d->m_desiredLabel.value_or(d->m_label));
    case Attribute::Group: return encodeMembership(d->m_desiredGroup.value_or(d->m_group));
    case Attribute::Count: break;
    }
    return {};
}

// One round of Reliable delivery: Set until acked, wait out the transition, then read back.
void DeviceManager::attempt(Device *d, Attribute a, int id)
{
    if (!stillWanted(d, a, id))
        return;
    const Device::Write &w = d->m_writes[slot(a)];
    if (m_clock.elapsed() >= w.deadline) {
        fail(d, a);
        return;
    }

    LanClient::Request request;
    request.target = d->m_serial;
    request.endpoint = d->m_endpoint;
    request.type = +setMessage(a);
    request.payload = setPayload(d, a, w.durationMs);
    request.await = LanClient::Await::Ack;
    request.timeoutMs = m_config->value(Config::ReplyTimeoutMs);
    request.retries = m_config->value(Config::SetAckRetries);   // then a fresh attempt, until the deadline
    request.onReply = [this, d, a, id, settleMs = w.durationMs](const Packet &) {
        markResponsive(d);
        QTimer::singleShot(settleMs, d, [this, d, a, id] { readBack(d, a, id); });   // dropped if d is forgotten
    };
    request.onFailure = [this, d, a, id] { attempt(d, a, id); };
    m_client->send(std::move(request));
}

void DeviceManager::readBack(Device *d, Attribute a, int id)
{
    if (!stillWanted(d, a, id))
        return;
    d->m_lastPolled = m_clock.elapsed();
    // applyState has already run by the time onReply does: if the State matched, the request is
    // settled and attempt() returns at once; otherwise the device didn't take it, so send again.
    const MessageType get = a == Attribute::Group ? MessageType::GetGroup : MessageType::LightGet;
    query(d, get, [this, d, a, id](const Packet &) { attempt(d, a, id); },
          [this, d, a, id] { markMissed(d); attempt(d, a, id); });
}

void DeviceManager::fail(Device *d, Attribute a)
{
    switch (a) {
    case Attribute::Power: d->m_lastFailure = *d->m_desiredPower ? tr("Didn't turn on") : tr("Didn't turn off"); break;
    case Attribute::Color: d->m_lastFailure = tr("Didn't change colour"); break;
    case Attribute::Label: d->m_lastFailure = tr("Didn't take the new name"); break;
    case Attribute::Group: d->m_lastFailure = tr("Didn't move to %1").arg(d->m_desiredGroup->label); break;
    case Attribute::Count: return;
    }
    clearDesired(d, a);
    emit d->changed();
    emit requestSettled(d, false);
}

void DeviceManager::clearDesired(Device *d, Attribute a)
{
    switch (a) {
    case Attribute::Power: d->m_desiredPower.reset(); break;
    case Attribute::Color: d->m_desiredColor.reset(); break;
    case Attribute::Label: d->m_desiredLabel.reset(); break;
    case Attribute::Group: d->m_desiredGroup.reset(); break;
    case Attribute::Count: break;
    }
}

// ---- Lumen Hub ---------------------------------------------------------------------------------

void DeviceManager::setHub(HubLink *hub)
{
    m_hub = hub;
    connect(hub, &HubLink::statusChanged, this, &DeviceManager::updateHubMode);
    connect(hub, &HubLink::updated, this, [this](const QSet<QString> &ids) {
        updateHubMode();
        if (m_viaHub) {
            for (const QString &id : ids)
                applyHub(id);
        }
    });
    connect(hub, &HubLink::removed, this, [this](const QStringList &ids) {
        if (!m_viaHub)
            return;
        for (Device *d : QList<Device *>(m_ordered)) {
            if (ids.contains(hubId(d->m_serial)))
                forget(d->serialString());
        }
    });
    updateHubMode();
}

void DeviceManager::updateHubMode()
{
    const bool want = m_hub && m_hub->connected() && m_hub->deviceCount() > 0;
    if (want == m_viaHub)
        return;
    m_viaHub = want;

    if (m_viaHub) {
        // The hub drives the lights now: stop polling and delivering, and show what it reports.
        m_pollTimer.stop();
        m_discovery->stop();
        for (Device *d : std::as_const(m_ordered)) {
            for (Device::Write &w : d->m_writes)
                w.id = ++m_nextWriteId;   // any delivery loop in flight stops at its next step
            d->m_desiredPower.reset();
            d->m_desiredColor.reset();
        }
        m_hubTargets.clear();
        for (auto it = m_hub->devices().cbegin(); it != m_hub->devices().cend(); ++it)
            applyHub(it.key());
    } else if (!m_lanDirect) {
        // DDS or nothing: without the hub nothing is known about the lights, so none is shown as responding.
        for (Device *d : std::as_const(m_ordered)) {
            if (d->m_online) {
                d->m_online = false;
                emit d->changed();
            }
        }
    } else {
        // Engineering (--lan): back to the lights directly; read every one afresh.
        m_pollTimer.start();
        m_discovery->start();
        for (Device *d : std::as_const(m_ordered))
            queryAll(d);
    }
    emit viaHubChanged();
}

void DeviceManager::setLanDirect(bool on)
{
    m_lanDirect = on;
    if (m_lanDirect && !m_viaHub)
        m_pollTimer.start();
    else if (!m_lanDirect)
        m_pollTimer.stop();
}

// A light as the hub reports it. The only place Device state is written from the hub.
void DeviceManager::applyHub(const QString &id)
{
    const auto it = m_hub->devices().constFind(id);
    if (it == m_hub->devices().cend())
        return;
    const hub::DeviceRecord &r = *it;
    const auto serial = serialFromString(QString::fromStdString(r.hardwareId));
    if (!serial)
        return;

    const QString address = QString::fromStdString(r.address);
    const qsizetype colon = address.lastIndexOf(QLatin1Char(':'));
    const Endpoint endpoint{ QHostAddress(address.left(colon)), quint16(colon > 0 ? address.mid(colon + 1).toUInt() : kDefaultPort) };

    Device *d = m_devices.value(serialToString(*serial));
    const bool added = !d;
    if (added) {
        d = new Device(*serial, endpoint, this);
        m_devices.insert(d->serialString(), d);
        m_ordered.append(d);
    } else if (!endpoint.address.isNull() && !(d->m_endpoint == endpoint)) {
        d->m_endpoint = endpoint;
    }

    d->m_label = QString::fromStdString(r.name);

    // Room: "lifx-" and the group's UUID in hex; empty for none.
    const QString roomId = QString::fromStdString(r.roomId);
    if (roomId.startsWith(QStringLiteral("lifx-"))) {
        const QByteArray groupId = QByteArray::fromHex(roomId.mid(5).toLatin1());
        const hub::RoomRecord *room = m_hub->room(roomId);
        const quint64 updatedAt = d->m_group.id == groupId ? d->m_group.updatedAt : 0;
        d->m_group = Membership{ groupId, room ? QString::fromStdString(room->name) : d->m_group.label, updatedAt };
        d->m_groupKnown = true;
    } else if (roomId.isEmpty()) {
        d->m_group = Membership{};
        d->m_groupKnown = true;
    }

    const QString spec = QString::fromStdString(r.specId);
    if (spec.startsWith(QStringLiteral("lifx-"))) {
        const quint32 pid = spec.mid(5).toUInt();
        if (pid != d->m_product.pid)
            d->m_product = lookupProduct(1, pid);
    }

    // Firmware as Lumen writes it: "3.90", the minor in two digits.
    const QStringList firmware = QString::fromStdString(r.firmware).split(QLatin1Char('.'));
    if (firmware.size() == 2) {
        const quint32 major = firmware[0].toUInt();
        const quint32 minor = firmware[1].toUInt();
        d->m_firmware = QStringLiteral("%1.%2").arg(major).arg(minor, 2, 10, QLatin1Char('0'));
        d->m_firmwareVersion = major << 16 | minor;
    }

    if (const hub::StateRecord *s = m_hub->state(id)) {
        d->m_online = s->reachability == hub::Reachability::Reachable;
        d->m_remembered = s->reachability == hub::Reachability::NotSeen;
        d->m_powered = s->on;
        d->m_color = hubHsbk(s->hue, s->saturation, s->brightness, s->kelvin);
        if (s->reportedAt > 0)
            d->m_lastSeen = QDateTime::fromMSecsSinceEpoch(s->reportedAt);
    }

    // What the hub is delivering, applied when the target itself changes, so a state update arriving
    // just after a command doesn't wipe the change that's pending here.
    const hub::TargetRecord *t = m_hub->target(id);
    if (t && m_hubTargets.value(id, -1) != t->requestedAt) {
        m_hubTargets.insert(id, t->requestedAt);
        const QString failure = QString::fromStdString(t->lastFailure);
        const auto apply = [this, d, &failure](auto &desired, bool pending, auto value, Attribute a) {
            const bool was = desired.has_value();
            d->m_writes[slot(a)].id = ++m_nextWriteId;   // our own wait for the hub's answer is over
            if (pending)
                desired = value;
            else
                desired.reset();
            if (was && !pending)
                emit requestSettled(d, failure.isEmpty());
        };
        apply(d->m_desiredPower, t->powerPending, t->on, Attribute::Power);
        apply(d->m_desiredColor, t->colorPending, hubHsbk(t->hue, t->saturation, t->brightness, t->kelvin), Attribute::Color);
        d->m_lastFailure = failure;
    }

    if (added) {
        emit deviceAdded(d);
        emit countChanged();
    }
    compareFirmware(d->m_product.pid);
    emit d->changed();
}

bool DeviceManager::sendToHub(Device *d, Attribute a, int durationMs)
{
    hub::Command c;
    c.deviceId = hubId(d->m_serial).toStdString();
    c.durationMs = durationMs;
    if (a == Attribute::Power) {
        c.setPower = true;
        c.on = d->m_desiredPower.value_or(d->m_powered);
    } else {
        const Hsbk h = d->m_desiredColor.value_or(d->m_color);
        c.setHue = c.setSaturation = c.setBrightness = c.setKelvin = true;
        c.hue = float(h.hue * 360.0 / 65536.0);
        c.saturation = float(h.saturation / 65535.0);
        c.brightness = float(h.brightness / 65535.0);
        c.kelvin = h.kelvin;
    }
    return m_hub->send(c);
}

} // namespace lumen
