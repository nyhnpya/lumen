#include "HubLink.h"

#include "Config.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QSysInfo>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace lumen {

namespace {
QString text(const std::string &s)
{
    return QString::fromStdString(s);
}
} // namespace

HubLink::HubLink(bool persistent, const QString &qosFile, QObject *parent)
    : QObject(parent)
    , m_persistent(persistent)
    , m_qosFile(qosFile)
{
    if (m_persistent) {
        QSettings s;
        m_enabled = s.value(QStringLiteral("hub/enabled"), true).toBool();
        m_domain = s.value(QStringLiteral("hub/domain"), kDefaultDomain).toInt();
        m_address = s.value(QStringLiteral("hub/address")).toString();
        m_security = s.value(QStringLiteral("hub/security")).toString();
        m_relay = s.value(QStringLiteral("hub/relay")).toString().trimmed();
        m_relayDomain = s.value(QStringLiteral("hub/relayDomain"), kRelayDomain).toInt();
    }
    // DDS Security: the directory the settings name, or else `security` beside the QoS file (the app's data
    // folder) when a device's files were put there.
    if (m_security.isEmpty() && !m_qosFile.isEmpty()) {
        const QString beside = QFileInfo(m_qosFile).absolutePath() + QStringLiteral("/security");
        if (QFileInfo::exists(beside + QStringLiteral("/identity_cert.pem")))
            m_security = beside;
    }

    m_rejoin.setInterval(30000);
    connect(&m_rejoin, &QTimer::timeout, this, [this] {
        if (m_present || !m_enabled || m_security.isEmpty() || !m_bus.isOpen())
            m_looking.restart();
        else if (m_looking.elapsed() >= kRejoinMs) {
            qInfo("hub: not heard for %d s with DDS Security; joining again", kRejoinMs / 1000);
            reopen();
        }
    });
    m_rejoin.start();
    m_looking.start();

    m_slowTimer.setSingleShot(true);
    connect(&m_slowTimer, &QTimer::timeout, this, [this] {
        m_slow = true;
        if (loading())
            qInfo("hub: the home hasn't arrived %d s after joining", slowS());
        emit statusChanged();
    });

    // A thermostat that never reports what was asked: give up on it after the configured wait.
    m_thermostatWait.setInterval(1000);
    connect(&m_thermostatWait, &QTimer::timeout, this, [this] {
        if (settleThermostats(true))
            emit thermostatsChanged();
        if (m_thermostatWants.isEmpty())
            m_thermostatWait.stop();
    });

    // Nexus calls this on its own threads; the records are read on ours. Bursts make one drain.
    m_bus.onActivity = [this] {
        if (!m_drainQueued.exchange(true))
            QMetaObject::invokeMethod(this, &HubLink::drain, Qt::QueuedConnection);
    };
    reopen();
}

HubLink::~HubLink()
{
    m_bus.close();   // before anything Nexus's threads could reach goes away
}

void HubLink::setEnabled(bool enabled)
{
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    save();
    reopen();
}

void HubLink::setDomain(int domain)
{
    domain = std::clamp(domain, 0, 232);
    if (domain == m_domain)
        return;
    m_domain = domain;
    save();
    reopen();
}

void HubLink::setAddress(const QString &address)
{
    const QString trimmed = address.trimmed();
    if (trimmed == m_address)
        return;
    m_address = trimmed;
    save();
    reopen();
}

void HubLink::setRelay(const QString &relay)
{
    const QString trimmed = relay.trimmed();
    if (trimmed == m_relay)
        return;
    m_relay = trimmed;
    save();
    reopen();
}

QString HubLink::relayError() const
{
    if (m_relay.isEmpty())
        return {};
    const int colon = m_relay.lastIndexOf(QLatin1Char(':'));
    if (colon <= 0 || relayPort() == 0)
        return QStringLiteral("A relay is an address and a port after a colon, such as 203.0.113.7:7600.");
    const QString host = m_relay.left(colon);
    // All digits and dots: an IPv4 address, four numbers 0 to 255 written plainly (no leading zero, which
    // some readers take as octal and others refuse).
    static const QRegularExpression numeric(QStringLiteral("^[0-9.]+$"));
    static const QRegularExpression ipv4(
        QStringLiteral("^((25[0-5]|2[0-4][0-9]|1[0-9][0-9]|[1-9]?[0-9])\\.){3}(25[0-5]|2[0-4][0-9]|1[0-9][0-9]|[1-9]?[0-9])$"));
    static const QRegularExpression name(
        QStringLiteral("^[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?(\\.[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?)*$"));
    if (numeric.match(host).hasMatch()) {
        if (!ipv4.match(host).hasMatch())
            return host + QStringLiteral(" isn't an IP address: it needs four numbers from 0 to 255, "
                                         "with no leading zeros, such as 203.0.113.7.");
    } else if (!name.match(host).hasMatch()) {
        return host + QStringLiteral(" isn't an IP address or a host name.");
    }
    return {};
}

int HubLink::relayPort() const
{
    const int colon = m_relay.lastIndexOf(QLatin1Char(':'));
    const int port = colon > 0 ? m_relay.mid(colon + 1).toInt() : 0;
    return port > 0 && port < 65536 ? port : 0;
}

QString HubLink::relayAddress() const
{
    return m_relay.left(m_relay.lastIndexOf(QLatin1Char(':')));
}

void HubLink::save()
{
    if (m_persistent) {
        QSettings s;
        s.setValue(QStringLiteral("hub/enabled"), m_enabled);
        s.setValue(QStringLiteral("hub/domain"), m_domain);
        s.setValue(QStringLiteral("hub/address"), m_address);
        if (m_relay.isEmpty())
            s.remove(QStringLiteral("hub/relay"));
        else
            s.setValue(QStringLiteral("hub/relay"), m_relay);
    }
    emit settingsChanged();
}

QString HubLink::status() const
{
    if (!available() || !m_enabled)
        return QStringLiteral("off");
    if (!m_error.isEmpty())
        return QStringLiteral("error");
    return m_present ? QStringLiteral("connected") : QStringLiteral("looking");
}

void HubLink::resume()
{
    reopen();
}

int HubLink::discoveryHeartbeatMs() const
{
    return m_config ? m_config->value(Config::HubDiscoveryHeartbeatMs)
                    : Config::field(Config::HubDiscoveryHeartbeatMs).defaultValue;
}

int HubLink::leaseS() const
{
    return m_config ? m_config->value(Config::HubLeaseS) : Config::field(Config::HubLeaseS).defaultValue;
}

int HubLink::slowS() const
{
    return m_config ? m_config->value(Config::HubSlowS) : Config::field(Config::HubSlowS).defaultValue;
}

void HubLink::setConfig(Config *config)
{
    if (m_config)
        disconnect(m_config, nullptr, this, nullptr);
    m_config = config;
    const auto rejoinIfMoved = [this] {
        if (m_bus.isOpen() && (discoveryHeartbeatMs() != m_joinedHeartbeatMs || leaseS() != m_joinedLeaseS))
            reopen();
    };
    if (m_config)
        connect(m_config, &Config::changed, this, rejoinIfMoved);
    rejoinIfMoved();
}

void HubLink::reopen()
{
    m_looking.restart();
    m_bus.close();
    m_devices.clear();
    m_rooms.clear();
    m_states.clear();
    m_targets.clear();
    m_schedules.clear();
    m_scenes.clear();
    m_receivers.clear();
    m_thermostats.clear();
    m_tvs.clear();
    m_energy.reset();
    m_weather.clear();
    m_weatherSearch.reset();
    m_computers.clear();
    m_timers.clear();
    m_groups.clear();
    m_watches.clear();
    m_links.clear();
    m_holds.clear();
    m_energyHistory.clear();
    m_settings.clear();
    m_searchBusy = false;
    m_place = {};
    m_present = false;
    m_keepsScenes = false;
    m_error.clear();
    // A new wait for the home begins, unless one is already running (joining again while still waiting,
    // as the DDS Security rejoin does, mustn't take back "the hub hasn't answered").
    if (m_homeArrived || (!m_slow && !m_slowTimer.isActive())) {
        m_homeArrived = false;
        m_slow = false;
        m_slowTimer.start(std::chrono::seconds(slowS()));
    }

    if (available() && m_enabled) {
        hub::Bus::Options o;
        o.domain = m_domain;
        o.participant = "lumen";
        // Multicast finds the hub on a wired network. The address is for a hub multicast doesn't
        // reach (one on Wi-Fi, most often): Lumen then announces itself to it directly.
        // Away from home, a Nexus Relay stands in for the hub: its "address:port", on the domain it carries
        // the home's topics to. The hub's own address is of no use from outside.
        if (viaRelay()) {
            o.domain = m_relayDomain;
            o.relay = relayAddress().toStdString();
            o.relayPort = relayPort();
            qInfo("hub: through the relay at %s, domain %d", qPrintable(m_relay), m_relayDomain);
        } else if (!m_address.isEmpty()) {
            o.peers.push_back(m_address.toStdString());
        }
        if (viaRelay() || !m_address.isEmpty() || !m_security.isEmpty())
            o.qosFile = m_qosFile.toStdString();
        o.security = m_security.toStdString();
        o.discoveryHeartbeatMs = discoveryHeartbeatMs();
        o.leaseS = leaseS();
        m_joinedHeartbeatMs = o.discoveryHeartbeatMs;
        m_joinedLeaseS = o.leaseS;
#if defined(Q_OS_MACOS)
        // An installed Lumen Home carries its security plugin; a development build finds Nexus's in /usr/local/lib.
        const QString plugin = QCoreApplication::applicationDirPath()
                               + QStringLiteral("/../Frameworks/libnexus_security.dylib");
        if (QFileInfo::exists(plugin))
            o.securityPlugin = QFileInfo(plugin).canonicalFilePath().toStdString();
#endif
        QDir().mkpath(QFileInfo(m_qosFile).absolutePath());
        std::string error;
        m_opened.start();
        m_loggedFound = false;
        m_loggedData = false;
        if (!m_bus.open(o, &error))
            m_error = text(error);
        else
            qInfo("hub: joined domain %d%s in %lld ms", o.domain, m_security.isEmpty() ? "" : " with DDS Security",
                  static_cast<long long>(m_opened.elapsed()));
    }
    emit statusChanged();   // not removed(): the lights are still there, only the link changed
    emit receiversChanged();
    emit thermostatsChanged();
    emit tvsChanged();
    emit energyChanged();
    emit weatherChanged();
    emit weatherSearchChanged();
    emit computersChanged();
    emit timersChanged();
    emit groupsChanged();
    emit holdsChanged();
    emit energyHistoryChanged();
    emit watchesChanged();
    emit wiringChanged();
    emit hubSettingsChanged();
}

void HubLink::drain()
{
    m_drainQueued = false;
    const hub::Updates u = m_bus.take();
    QSet<QString> changed;

    // How long it takes: the hub found (its command reader matched), then the first of its data.
    if (m_opened.isValid() && !m_loggedFound && m_bus.hubPresent()) {
        m_loggedFound = true;
        qInfo("hub: found the hub %lld ms after joining", static_cast<long long>(m_opened.elapsed()));
    }
    if (m_opened.isValid() && !m_loggedData && (!u.devices.empty() || !u.states.empty())) {
        m_loggedData = true;
        qInfo("hub: first lights (%zu devices, %zu states) %lld ms after joining", u.devices.size(), u.states.size(),
              static_cast<long long>(m_opened.elapsed()));
    }

    for (const hub::DeviceRecord &d : u.devices) {
        m_devices.insert(text(d.id), d);
        changed << text(d.id);
    }
    for (const hub::StateRecord &s : u.states) {
        m_states.insert(text(s.deviceId), s);
        changed << text(s.deviceId);
    }
    for (const hub::TargetRecord &t : u.targets) {
        m_targets.insert(text(t.deviceId), t);
        changed << text(t.deviceId);
    }
    // A room renamed changes every light in it.
    QSet<QString> rooms;
    for (const hub::RoomRecord &r : u.rooms) {
        m_rooms.insert(text(r.id), r);
        rooms << text(r.id);
    }
    for (const std::string &id : u.goneRooms) {
        m_rooms.remove(text(id));
        rooms << text(id);
    }
    if (!rooms.isEmpty()) {
        for (auto it = m_devices.cbegin(); it != m_devices.cend(); ++it) {
            if (rooms.contains(text(it->roomId)))
                changed << it.key();
        }
    }

    QStringList gone;
    for (const std::string &id : u.goneDevices) {
        m_devices.remove(text(id));
        m_states.remove(text(id));
        m_targets.remove(text(id));
        changed.remove(text(id));
        gone << text(id);
    }

    bool automations = !u.places.empty() || !u.schedules.empty() || !u.goneSchedules.empty();
    for (const hub::PlaceRecord &p : u.places)
        m_place = p;
    for (const hub::ScheduleRecord &s : u.schedules)
        m_schedules.insert(text(s.id), s);
    for (const std::string &id : u.goneSchedules)
        m_schedules.remove(text(id));

    const bool scenes = !u.scenes.empty() || !u.goneScenes.empty();
    for (const hub::SceneRecord &s : u.scenes)
        m_scenes.insert(text(s.id), s);
    for (const std::string &id : u.goneScenes)
        m_scenes.remove(text(id));

    const bool receivers = !u.receivers.empty() || !u.goneReceivers.empty();
    for (const hub::AvReceiverRecord &r : u.receivers)
        m_receivers.insert(text(r.id), r);
    for (const std::string &id : u.goneReceivers)
        m_receivers.remove(text(id));

    const bool thermostats = !u.thermostats.empty() || !u.goneThermostats.empty();
    for (const hub::ThermostatRecord &t : u.thermostats)
        m_thermostats.insert(text(t.id), t);
    for (const std::string &id : u.goneThermostats)
        m_thermostats.remove(text(id));

    const bool tvs = !u.tvs.empty() || !u.goneTvs.empty();
    for (const hub::TvRecord &t : u.tvs)
        m_tvs.insert(text(t.id), t);
    for (const std::string &id : u.goneTvs)
        m_tvs.remove(text(id));

    const bool energy = !u.energy.empty();
    if (energy)
        m_energy = u.energy.back();

    const bool weather = !u.weather.empty() || !u.goneWeather.empty();
    for (const hub::WeatherRecord &w : u.weather)
        m_weather.insert(text(w.id), w);
    for (const std::string &id : u.goneWeather)
        m_weather.remove(text(id));

    const bool computers = !u.computers.empty() || !u.goneComputers.empty();
    for (const hub::ComputerRecord &c : u.computers)
        m_computers.insert(text(c.id), c);
    for (const std::string &id : u.goneComputers)
        m_computers.remove(text(id));

    const bool timers = !u.timers.empty() || !u.goneTimers.empty();
    for (const hub::TimerRecord &t : u.timers)
        m_timers.insert(text(t.id), t);
    for (const std::string &id : u.goneTimers)
        m_timers.remove(text(id));

    const bool watches = !u.watches.empty() || !u.goneWatches.empty();
    for (const hub::WatchRecord &w : u.watches)
        m_watches.insert(text(w.id), w);
    for (const std::string &id : u.goneWatches)
        m_watches.remove(text(id));

    const bool links = !u.avLinks.empty() || !u.goneAvLinks.empty();
    for (const hub::AvLinkRecord &l : u.avLinks)
        m_links.insert(text(l.id), l);
    for (const std::string &id : u.goneAvLinks)
        m_links.remove(text(id));

    const bool groups = !u.groups.empty() || !u.goneGroups.empty();
    for (const hub::LightGroupRecord &g : u.groups)
        m_groups.insert(text(g.id), g);
    for (const std::string &id : u.goneGroups)
        m_groups.remove(text(id));

    const bool holds = !u.holds.empty() || !u.goneHolds.empty();
    for (const hub::HoldRecord &h : u.holds)
        m_holds.insert(text(h.id), h);
    for (const std::string &id : u.goneHolds)
        m_holds.remove(text(id));

    const bool settings = !u.settings.empty() || !u.goneSettings.empty();
    for (const hub::HubSettingRecord &s : u.settings)
        m_settings.insert(text(s.name), s);
    for (const std::string &name : u.goneSettings)
        m_settings.remove(text(name));

    const bool history = !u.energyHistory.empty();
    for (const hub::EnergyHistoryRecord &h : u.energyHistory)
        m_energyHistory.insert(text(h.range), h);

    const bool model = !u.models.empty();
    for (const hub::ModelRecord &r : u.models)
        m_model = r;

    bool searched = false;
    const std::string me = clientName();
    for (const hub::WeatherSearchRecord &s : u.weatherSearches) {
        if (s.client != me)
            continue;
        m_weatherSearch = s;
        // The answer to what was asked last ends the wait; an older one's doesn't.
        if (!s.busy && text(s.text) == m_searchText.trimmed())
            m_searchBusy = false;
        searched = true;
    }

    // The hub is there while it's matched and vouching for its lights (their liveliness, asserted every couple
    // of seconds). Matching alone outlasts the hub by its participant lease (minutes): Wi-Fi off, or the hub
    // stopped, and everything would go on showing what it last reported. DDS or nothing (2026-12-29).
    const bool lightsLive = m_bus.hubLightsLive();
    const bool present = m_bus.hubPresent() && lightsLive;
    const bool keepsScenes = m_bus.hubKeepsScenes();
    const bool presentMoved = present != m_present;
    bool statusMoved = presentMoved || keepsScenes != m_keepsScenes || lightsLive != m_lightsLive
                             || !u.devices.empty() || !gone.isEmpty();
    m_present = present;
    m_keepsScenes = keepsScenes;
    m_lightsLive = lightsLive;
    if (!m_homeArrived && m_present && !m_devices.empty()) {
        m_homeArrived = true;
        m_slowTimer.stop();
        statusMoved = true;
    }
    if (!changed.isEmpty())
        emit updated(changed);
    if (!gone.isEmpty())
        emit removed(gone);
    if (statusMoved)
        emit statusChanged();
    if (automations)
        emit automationsChanged();
    if (scenes)
        emit scenesChanged();
    if (receivers || presentMoved)
        emit receiversChanged();   // "connected" follows the hub's too
    if (thermostats)
        settleThermostats(false);   // what was asked and is now reported shows as reported, in this redraw
    if (thermostats || presentMoved)
        emit thermostatsChanged();
    if (tvs || presentMoved)
        emit tvsChanged();
    if (energy)
        emit energyChanged();
    if (weather)
        emit weatherChanged();
    if (searched)
        emit weatherSearchChanged();
    if (computers)
        emit computersChanged();
    if (timers)
        emit timersChanged();
    if (groups)
        emit groupsChanged();
    if (watches || presentMoved)
        emit watchesChanged();   // "on" follows the hub's presence too
    if (links)
        emit wiringChanged();
    if (holds)
        emit holdsChanged();
    if (history)
        emit energyHistoryChanged();
    if (settings)
        emit hubSettingsChanged();
    if (model)
        emit modelChanged();
}

const hub::RoomRecord *HubLink::room(const QString &id) const
{
    const auto it = m_rooms.constFind(id);
    return it == m_rooms.cend() ? nullptr : &*it;
}

const hub::StateRecord *HubLink::state(const QString &deviceId) const
{
    const auto it = m_states.constFind(deviceId);
    return it == m_states.cend() ? nullptr : &*it;
}

const hub::TargetRecord *HubLink::target(const QString &deviceId) const
{
    const auto it = m_targets.constFind(deviceId);
    return it == m_targets.cend() ? nullptr : &*it;
}

bool HubLink::send(hub::Command command)
{
    if (!m_present)
        return false;
    command.client = ("Lumen Home on " + QSysInfo::machineHostName()).toStdString();
    command.sentAt = QDateTime::currentMSecsSinceEpoch();
    return m_bus.send(command);
}

// ---- Automations --------------------------------------------------------------------------------

namespace {
const char *const kKinds[] = { "time", "sunrise", "sunset", "dawn", "dusk" };

QString kindName(int32_t kind)
{
    return QString::fromLatin1(kKinds[std::clamp(kind, 0, 4)]);
}

int32_t kindOf(const QString &name)
{
    for (int32_t i = 0; i < 5; ++i) {
        if (name == QLatin1String(kKinds[i]))
            return i;
    }
    return 0;
}
} // namespace

QVariantMap HubLink::scheduleMap(const hub::ScheduleRecord &s)
{
    QStringList targets;
    for (const std::string &t : s.targets)
        targets << text(t);
    return {
        { QStringLiteral("id"), text(s.id) },
        { QStringLiteral("name"), text(s.name) },
        { QStringLiteral("enabled"), s.enabled },
        { QStringLiteral("days"), int(s.days) },
        { QStringLiteral("atKind"), kindName(s.at.kind) },
        { QStringLiteral("atMinutes"), s.at.minutes },
        { QStringLiteral("turnOn"), s.turnOn },
        { QStringLiteral("brightness"), s.setBrightness ? QVariant(double(s.brightness)) : QVariant() },
        { QStringLiteral("hue"), s.setHue ? QVariant(double(s.hue)) : QVariant() },
        { QStringLiteral("saturation"), s.setSaturation ? QVariant(double(s.saturation)) : QVariant() },
        { QStringLiteral("kelvin"), s.setKelvin ? QVariant(s.kelvin) : QVariant() },
        { QStringLiteral("fadeMs"), s.fadeMs },
        { QStringLiteral("targets"), targets },
        { QStringLiteral("offAfterMinutes"), s.offAfterMinutes },
        { QStringLiteral("offAtKind"), s.hasOffAt ? kindName(s.offAt.kind) : QString() },
        { QStringLiteral("offAtMinutes"), s.offAt.minutes },
        { QStringLiteral("nextOn"), double(s.nextOn) },
        { QStringLiteral("nextOff"), double(s.nextOff) },
        { QStringLiteral("lastRun"), double(s.lastRun) },
    };
}

hub::ScheduleRecord HubLink::scheduleRecord(const QVariantMap &m)
{
    const auto set = [&m](const char *key) { return m.contains(QLatin1String(key)) && !m.value(QLatin1String(key)).isNull(); };
    hub::ScheduleRecord s;
    s.id = m.value(QStringLiteral("id")).toString().toStdString();
    s.name = m.value(QStringLiteral("name")).toString().left(64).toStdString();
    s.enabled = m.value(QStringLiteral("enabled"), true).toBool();
    s.days = uint8_t(m.value(QStringLiteral("days"), 0x7F).toInt() & 0x7F);
    s.at = { kindOf(m.value(QStringLiteral("atKind")).toString()), m.value(QStringLiteral("atMinutes")).toInt() };
    s.turnOn = m.value(QStringLiteral("turnOn"), true).toBool();
    s.setBrightness = set("brightness");
    s.brightness = m.value(QStringLiteral("brightness")).toFloat();
    s.setHue = set("hue");
    s.hue = m.value(QStringLiteral("hue")).toFloat();
    s.setSaturation = set("saturation");
    s.saturation = m.value(QStringLiteral("saturation")).toFloat();
    s.setKelvin = set("kelvin");
    s.kelvin = m.value(QStringLiteral("kelvin")).toInt();
    s.fadeMs = m.value(QStringLiteral("fadeMs"), -1).toInt();
    for (const QVariant &t : m.value(QStringLiteral("targets")).toList())
        s.targets.push_back(t.toString().toStdString());
    s.offAfterMinutes = m.value(QStringLiteral("offAfterMinutes")).toInt();
    const QString offKind = m.value(QStringLiteral("offAtKind")).toString();
    s.hasOffAt = !offKind.isEmpty();
    s.offAt = { kindOf(offKind), m.value(QStringLiteral("offAtMinutes")).toInt() };
    return s;
}

QVariantList HubLink::receivers() const
{
    QList<const hub::AvReceiverRecord *> list;
    for (const hub::AvReceiverRecord &r : m_receivers)
        list << &r;
    std::sort(list.begin(), list.end(), [](const hub::AvReceiverRecord *a, const hub::AvReceiverRecord *b) {
        return QString::compare(text(a->name), text(b->name), Qt::CaseInsensitive) < 0;
    });
    QVariantList out;
    for (const hub::AvReceiverRecord *r : list) {
        QVariantList sources;
        for (const hub::AvSourceRecord &s : r->sources)
            sources << QVariantMap{ { QStringLiteral("code"), text(s.code) }, { QStringLiteral("name"), text(s.name) } };
        out << QVariantMap{
            { QStringLiteral("id"), text(r->id) },
            { QStringLiteral("name"), text(r->name) },
            { QStringLiteral("address"), text(r->address) },
            // As the hub last heard: with the hub gone, nothing can be asked of the receiver.
            { QStringLiteral("connected"), r->connected && m_present },
            { QStringLiteral("power"), r->power },
            { QStringLiteral("volume"), r->volume / 10.0 },
            { QStringLiteral("maxVolume"), r->maxVolume / 10.0 },
            { QStringLiteral("mute"), r->mute },
            { QStringLiteral("input"), text(r->input) },
            { QStringLiteral("soundMode"), text(r->soundMode) },
            { QStringLiteral("sources"), sources },
        };
    }
    return out;
}

QStringList HubLink::soundModes() const
{
    return { QStringLiteral("MOVIE"), QStringLiteral("MUSIC"), QStringLiteral("GAME"), QStringLiteral("DIRECT"),
             QStringLiteral("STEREO"), QStringLiteral("AUTO") };
}

bool HubLink::sendAv(const QString &id, hub::AvAction action, bool on, int32_t value, const QString &text)
{
    return m_present
           && m_bus.sendAv(("Lumen Home on " + QSysInfo::machineHostName()).toStdString(), id.toStdString(), action, on, value,
                           text.toStdString());
}

bool HubLink::receiverPower(const QString &id, bool on)
{
    return sendAv(id, hub::AvAction::Power, on, 0, {});
}

bool HubLink::receiverVolume(const QString &id, double volume)
{
    return sendAv(id, hub::AvAction::Volume, false, int32_t(std::lround(volume * 10.0)), {});
}

bool HubLink::receiverStep(const QString &id, int direction)
{
    return direction != 0 && sendAv(id, hub::AvAction::VolumeStep, false, direction > 0 ? 1 : -1, {});
}

bool HubLink::receiverMute(const QString &id, bool on)
{
    return sendAv(id, hub::AvAction::Mute, on, 0, {});
}

bool HubLink::receiverInput(const QString &id, const QString &code)
{
    return sendAv(id, hub::AvAction::Input, false, 0, code);
}

bool HubLink::receiverSoundMode(const QString &id, const QString &mode)
{
    return sendAv(id, hub::AvAction::SoundMode, false, 0, mode);
}

QVariantList HubLink::thermostats() const
{
    static const char *const modes[] = { "off", "heat", "cool", "heat-cool" };
    QList<const hub::ThermostatRecord *> list;
    for (const hub::ThermostatRecord &t : m_thermostats)
        list << &t;
    std::sort(list.begin(), list.end(), [](const hub::ThermostatRecord *a, const hub::ThermostatRecord *b) {
        return QString::compare(text(a->name), text(b->name), Qt::CaseInsensitive) < 0;
    });
    QVariantList out;
    for (const hub::ThermostatRecord *t : list) {
        const int mode = std::clamp(int(t->mode), 0, 3);
        QVariantMap m{
            { QStringLiteral("id"), text(t->id) },
            { QStringLiteral("name"), text(t->name) },
            // As the hub last heard: with the hub gone, nothing can be asked of it.
            { QStringLiteral("online"), t->online && m_present },
            { QStringLiteral("temperature"), double(t->temperature) },
            { QStringLiteral("humidity"), double(t->humidity) },
            { QStringLiteral("target"), double(t->target) },
            { QStringLiteral("targetLow"), double(t->targetLow) },
            { QStringLiteral("targetHigh"), double(t->targetHigh) },
            { QStringLiteral("mode"), QString::fromLatin1(modes[mode]) },
            { QStringLiteral("eco"), t->eco },
            { QStringLiteral("heating"), t->heating },
            { QStringLiteral("cooling"), t->cooling },
            { QStringLiteral("canHeat"), t->canHeat },
            { QStringLiteral("canCool"), t->canCool },
            { QStringLiteral("scale"), t->scale == "F" ? QStringLiteral("F") : QStringLiteral("C") },
        };
        // What this app asked for and the thermostat hasn't reported yet.
        const auto want = m_thermostatWants.constFind(text(t->id));
        if (want != m_thermostatWants.cend()) {
            if (!qIsNaN(want->target))
                m.insert(QStringLiteral("wantTarget"), want->target);
            if (!qIsNaN(want->low))
                m.insert(QStringLiteral("wantLow"), want->low);
            if (!qIsNaN(want->high))
                m.insert(QStringLiteral("wantHigh"), want->high);
            m.insert(QStringLiteral("unconfirmed"), want->unconfirmed);
        }
        out << m;
    }
    return out;
}

bool HubLink::sendThermostat(const QString &id, hub::ThermostatAction action, double target, double low, double high,
                             hub::ThermostatMode mode, bool eco)
{
    return m_present
           && m_bus.sendThermostat(("Lumen Home on " + QSysInfo::machineHostName()).toStdString(), id.toStdString(), action,
                                   float(target), float(low), float(high), mode, eco);
}

bool HubLink::thermostatTarget(const QString &id, double celsius)
{
    if (!sendThermostat(id, hub::ThermostatAction::Target, celsius, 0, 0, hub::ThermostatMode::Off, false))
        return false;
    ThermostatWant want;
    want.target = celsius;
    want.since.start();
    m_thermostatWants.insert(id, want);
    m_thermostatWait.start();
    settleThermostats(false);
    emit thermostatsChanged();
    return true;
}

bool HubLink::thermostatRange(const QString &id, double low, double high)
{
    if (!sendThermostat(id, hub::ThermostatAction::Range, 0, low, high, hub::ThermostatMode::Off, false))
        return false;
    ThermostatWant want;
    want.low = low;
    want.high = high;
    want.since.start();
    m_thermostatWants.insert(id, want);
    m_thermostatWait.start();
    settleThermostats(false);
    emit thermostatsChanged();
    return true;
}

int HubLink::thermostatConfirmMs() const
{
    const int s = m_config ? m_config->value(Config::ThermostatConfirmS)
                           : Config::field(Config::ThermostatConfirmS).defaultValue;
    return s * 1000;
}

bool HubLink::settleThermostats(bool expire)
{
    // Nest keeps °C to a tenth or so; a step on the screen is at least 0.5 °C (1 °F is 0.56).
    constexpr double kSame = 0.2;
    bool moved = false;
    for (auto it = m_thermostatWants.begin(); it != m_thermostatWants.end();) {
        ThermostatWant &w = it.value();
        const auto t = m_thermostats.constFind(it.key());
        if (t != m_thermostats.cend() && !w.unconfirmed) {
            if (!qIsNaN(w.target) && std::abs(double(t->target) - w.target) <= kSame) {
                w.target = qQNaN();
                moved = true;
            }
            if (!qIsNaN(w.low) && !qIsNaN(w.high) && std::abs(double(t->targetLow) - w.low) <= kSame
                && std::abs(double(t->targetHigh) - w.high) <= kSame) {
                w.low = w.high = qQNaN();
                moved = true;
            }
        }
        const bool asking = !qIsNaN(w.target) || !qIsNaN(w.low) || !qIsNaN(w.high);
        if (!asking && !w.unconfirmed) {
            it = m_thermostatWants.erase(it);
            continue;
        }
        if (expire && asking && w.since.elapsed() >= thermostatConfirmMs()) {
            qInfo("hub: thermostat %s didn't report what was asked within %d s", qPrintable(it.key()),
                  thermostatConfirmMs() / 1000);
            w.target = w.low = w.high = qQNaN();
            w.unconfirmed = true;
            moved = true;
        }
        // Say it didn't take for as long again, then let it go.
        if (expire && w.unconfirmed && w.since.elapsed() >= 2 * thermostatConfirmMs()) {
            it = m_thermostatWants.erase(it);
            moved = true;
            continue;
        }
        ++it;
    }
    return moved;
}

bool HubLink::thermostatMode(const QString &id, const QString &mode)
{
    const hub::ThermostatMode m = mode == QLatin1String("heat")        ? hub::ThermostatMode::Heat
                                  : mode == QLatin1String("cool")      ? hub::ThermostatMode::Cool
                                  : mode == QLatin1String("heat-cool") ? hub::ThermostatMode::HeatCool
                                                                       : hub::ThermostatMode::Off;
    return sendThermostat(id, hub::ThermostatAction::Mode, 0, 0, 0, m, false);
}

bool HubLink::thermostatEco(const QString &id, bool eco)
{
    return sendThermostat(id, hub::ThermostatAction::Eco, 0, 0, 0, hub::ThermostatMode::Off, eco);
}

QVariantList HubLink::tvs() const
{
    static const char *const pairings[] = { "unpaired", "pairing", "paired", "denied" };
    static const char *const powers[] = { "off", "standby", "on" };
    QList<const hub::TvRecord *> list;
    for (const hub::TvRecord &t : m_tvs)
        list << &t;
    std::sort(list.begin(), list.end(), [](const hub::TvRecord *a, const hub::TvRecord *b) {
        return QString::compare(text(a->name), text(b->name), Qt::CaseInsensitive) < 0;
    });
    QVariantList out;
    for (const hub::TvRecord *t : list) {
        QVariantList apps;
        for (const hub::TvAppRecord &a : t->apps)
            apps << QVariantMap{ { QStringLiteral("id"), text(a.id) }, { QStringLiteral("name"), text(a.name) } };
        out << QVariantMap{
            { QStringLiteral("id"), text(t->id) },
            { QStringLiteral("kind"), text(t->kind) },
            { QStringLiteral("name"), text(t->name) },
            { QStringLiteral("model"), text(t->model) },
            { QStringLiteral("waitingForPin"), t->waitingForPin },
            { QStringLiteral("error"), text(t->error) },
            { QStringLiteral("pairing"), QString::fromLatin1(pairings[std::clamp(int(t->pairing), 0, 3)]) },
            // As the hub last heard: with the hub gone, nothing can be asked of the TV.
            { QStringLiteral("connected"), t->connected && m_present },
            { QStringLiteral("power"), QString::fromLatin1(powers[std::clamp(int(t->power), 0, 2)]) },
            { QStringLiteral("canWake"), t->canWake },
            { QStringLiteral("apps"), apps },
            { QStringLiteral("app"), text(t->app) },
        };
    }
    return out;
}

QVariantMap HubLink::energy() const
{
    if (!m_energy)
        return {};
    QVariantList devices;
    for (const hub::EnergyUseRecord &d : m_energy->devices)
        devices << QVariantMap{
            { QStringLiteral("id"), text(d.id) },
            { QStringLiteral("name"), text(d.name) },
            { QStringLiteral("kind"), text(d.kind) },
            { QStringLiteral("watts"), d.watts },
            { QStringLiteral("todayKwh"), d.todayWh / 1000.0 },
            { QStringLiteral("monthKwh"), d.monthWh / 1000.0 },
        };
    // The hub sends them most used first; kept so whatever arrives.
    std::stable_sort(devices.begin(), devices.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("monthKwh")).toDouble() > b.toMap().value(QStringLiteral("monthKwh")).toDouble();
    });
    QVariantList months;
    for (const hub::EnergyMonthRecord &m : m_energy->months)
        months << QVariantMap{ { QStringLiteral("month"), text(m.month) }, { QStringLiteral("kwh"), m.wh / 1000.0 } };
    return QVariantMap{
        { QStringLiteral("watts"), m_energy->watts },
        { QStringLiteral("todayKwh"), m_energy->todayWh / 1000.0 },
        { QStringLiteral("monthKwh"), m_energy->monthWh / 1000.0 },
        { QStringLiteral("updated"), qint64(m_energy->updated) },
        { QStringLiteral("devices"), devices },
        { QStringLiteral("months"), months },
    };
}

std::string HubLink::clientName()
{
    return ("Lumen Home on " + QSysInfo::machineHostName()).toStdString();
}

QVariantList HubLink::computers() const
{
    QList<const hub::ComputerRecord *> list;
    for (const hub::ComputerRecord &c : m_computers)
        list << &c;
    std::sort(list.begin(), list.end(), [](const hub::ComputerRecord *a, const hub::ComputerRecord *b) {
        if (a->present != b->present)
            return a->present;
        return QString::compare(text(a->name), text(b->name), Qt::CaseInsensitive) < 0;
    });
    QVariantList out;
    for (const hub::ComputerRecord *c : list) {
        out << QVariantMap{
            { QStringLiteral("id"), text(c->id) },
            { QStringLiteral("name"), text(c->name) },
            { QStringLiteral("model"), text(c->model) },
            { QStringLiteral("os"), text(c->os) },
            { QStringLiteral("address"), text(c->address) },
            { QStringLiteral("present"), c->present },
            { QStringLiteral("measured"), c->measured },
            { QStringLiteral("watts"), c->watts },
            { QStringLiteral("cpuPercent"), c->cpuPercent },
            { QStringLiteral("temperatureC"), c->hasTemperature ? double(c->temperatureC) : qQNaN() },
            { QStringLiteral("uptimeS"), qint64(c->uptimeS) },
            { QStringLiteral("lastSeen"), qint64(c->lastSeen) },
            { QStringLiteral("version"), text(c->version) },
            { QStringLiteral("source"), text(c->source) },
        };
    }
    return out;
}

void HubLink::forgetComputer(const QString &id)
{
    if (m_bus.isOpen())
        m_bus.sendForgetComputer(clientName(), id.toStdString());
}

QVariantList HubLink::timers() const
{
    QList<const hub::TimerRecord *> list;
    for (const hub::TimerRecord &t : m_timers)
        list << &t;
    // Ringing first (longest ringing first), then running by when each ends, then paused by what's left.
    const auto rank = [](const hub::TimerRecord *t) {
        return t->state == hub::TimerState::Ringing ? 0 : t->state == hub::TimerState::Running ? 1 : 2;
    };
    const auto when = [](const hub::TimerRecord *t) {
        return t->state == hub::TimerState::Ringing ? t->rangAt
               : t->state == hub::TimerState::Running ? t->endsAt
                                                      : t->remainingMs;
    };
    std::sort(list.begin(), list.end(), [&](const hub::TimerRecord *a, const hub::TimerRecord *b) {
        if (rank(a) != rank(b))
            return rank(a) < rank(b);
        return when(a) < when(b);
    });
    QVariantList out;
    for (const hub::TimerRecord *t : list) {
        const char *state = t->state == hub::TimerState::Ringing ? "ringing"
                            : t->state == hub::TimerState::Paused ? "paused"
                                                                  : "running";
        out << QVariantMap{
            { QStringLiteral("id"), text(t->id) },
            { QStringLiteral("label"), text(t->label) },
            { QStringLiteral("state"), QString::fromLatin1(state) },
            { QStringLiteral("durationMs"), qint64(t->durationMs) },
            { QStringLiteral("endsAt"), qint64(t->endsAt) },
            { QStringLiteral("remainingMs"), qint64(t->remainingMs) },
            { QStringLiteral("rangAt"), qint64(t->rangAt) },
            { QStringLiteral("createdBy"), text(t->createdBy) },
        };
    }
    return out;
}

// Serials: "d0:73:d5:00:00:01" here, the hub's Device.id "lifx-d073d5000001" there.
static QString serialOfDevice(const std::string &deviceId)
{
    QString hex = QString::fromStdString(deviceId);
    if (hex.startsWith(QStringLiteral("lifx-")))
        hex = hex.mid(5);
    QStringList pairs;
    for (int i = 0; i + 1 < hex.size(); i += 2)
        pairs << hex.mid(i, 2);
    return pairs.join(QLatin1Char(':'));
}

QVariantList HubLink::watches() const
{
    QList<const hub::WatchRecord *> list;
    for (const hub::WatchRecord &w : m_watches)
        list << &w;
    std::sort(list.begin(), list.end(), [](const hub::WatchRecord *a, const hub::WatchRecord *b) {
        return QString::localeAwareCompare(text(a->name), text(b->name)) < 0;
    });
    QVariantList out;
    for (const hub::WatchRecord *w : list) {
        QVariantList parts;
        for (const hub::WatchPartRecord &p : w->parts) {
            parts << QVariantMap{
                { QStringLiteral("device"), text(p.device) },
                { QStringLiteral("name"), text(p.name) },
                { QStringLiteral("role"), text(p.role) },
                { QStringLiteral("kind"), text(p.kind) },
                { QStringLiteral("input"), text(p.input) },
                { QStringLiteral("ready"), p.ready && m_present },
                { QStringLiteral("state"), text(p.state) },
            };
        }
        out << QVariantMap{
            { QStringLiteral("id"), text(w->id) },
            { QStringLiteral("name"), text(w->name) },
            { QStringLiteral("source"), text(w->source) },
            { QStringLiteral("screen"), text(w->screen) },
            { QStringLiteral("sound"), text(w->sound) },
            // As the hub last worked it out: with the hub gone, nothing can be asked of it.
            { QStringLiteral("state"), m_present ? text(w->state) : QStringLiteral("off") },
            { QStringLiteral("on"), m_present && w->state == "on" },
            { QStringLiteral("connected"), m_present },
            { QStringLiteral("volumeKnown"), w->volumeKnown },
            { QStringLiteral("volume"), double(w->volume) },
            { QStringLiteral("maxVolume"), double(w->maxVolume) },
            { QStringLiteral("muted"), w->muted },
            { QStringLiteral("parts"), parts },
        };
    }
    return out;
}

QVariantList HubLink::wiring() const
{
    QVariantList out;
    for (const hub::AvLinkRecord &l : m_links) {
        out << QVariantMap{
            { QStringLiteral("id"), text(l.id) },
            { QStringLiteral("from"), text(l.from) },
            { QStringLiteral("fromPort"), text(l.fromPort) },
            { QStringLiteral("to"), text(l.to) },
            { QStringLiteral("toInput"), text(l.toInput) },
            { QStringLiteral("signal"), text(l.signal) },
        };
    }
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("id")).toString() < b.toMap().value(QStringLiteral("id")).toString();
    });
    return out;
}

bool HubLink::watchPower(const QString &id, bool on)
{
    return m_present && m_bus.sendWatch(clientName(), id.toStdString(), on ? hub::WatchAction::On : hub::WatchAction::Off, 0, 0,
                                        false, {});
}

bool HubLink::watchVolume(const QString &id, double volume)
{
    return m_present && m_bus.sendWatch(clientName(), id.toStdString(), hub::WatchAction::Volume, float(volume), 0, false, {});
}

bool HubLink::watchStep(const QString &id, int direction)
{
    return m_present
           && m_bus.sendWatch(clientName(), id.toStdString(), hub::WatchAction::Step, 0, direction > 0 ? 1 : -1, false, {});
}

bool HubLink::watchMute(const QString &id, bool on)
{
    return m_present && m_bus.sendWatch(clientName(), id.toStdString(), hub::WatchAction::Mute, 0, 0, on, {});
}

bool HubLink::watchKey(const QString &id, const QString &key)
{
    return m_present && m_bus.sendWatch(clientName(), id.toStdString(), hub::WatchAction::Key, 0, 0, false, key.toStdString());
}

bool HubLink::putLink(const QString &id, const QString &from, const QString &fromPort, const QString &to,
                      const QString &toInput, const QString &signal)
{
    hub::AvLinkRecord l;
    l.id = (id.isEmpty() ? QStringLiteral("link-") + QUuid::createUuid().toString(QUuid::Id128).left(12) : id).toStdString();
    l.from = from.toStdString();
    l.fromPort = fromPort.toStdString();
    l.to = to.toStdString();
    l.toInput = toInput.toStdString();
    l.signal = signal.isEmpty() ? std::string("av") : signal.toStdString();
    return m_present && !l.from.empty() && !l.to.empty() && m_bus.sendAvLink(clientName(), hub::AvLinkAction::Put, l);
}

QVariantList HubLink::hubSettings() const
{
    QList<const hub::HubSettingRecord *> list;
    for (const hub::HubSettingRecord &s : m_settings)
        list << &s;
    std::sort(list.begin(), list.end(), [](const hub::HubSettingRecord *a, const hub::HubSettingRecord *b) {
        return a->order != b->order ? a->order < b->order : a->name < b->name;
    });
    QVariantList out;
    for (const hub::HubSettingRecord *s : list) {
        static const char *const kinds[] = { "number", "text", "switch" };
        static const char *const applies[] = { "now", "nextStart", "learned" };
        const int kind = std::clamp(int(s->kind), 0, 2);
        QVariant value = text(s->text);
        QVariant defaultValue = text(s->defaultText);
        if (s->kind == hub::HubSettingKind::Number) {
            value = s->number;
            defaultValue = s->defaultNumber;
        } else if (s->kind == hub::HubSettingKind::Switch) {
            value = s->number != 0;
            defaultValue = s->defaultNumber != 0;
        }
        out << QVariantMap{
            { QStringLiteral("name"), text(s->name) },
            { QStringLiteral("kind"), QString::fromLatin1(kinds[kind]) },
            { QStringLiteral("value"), value },
            { QStringLiteral("group"), text(s->group) },
            { QStringLiteral("label"), text(s->label) },
            { QStringLiteral("unit"), text(s->unit) },
            { QStringLiteral("min"), s->min },
            { QStringLiteral("max"), s->max },
            { QStringLiteral("step"), s->step },
            { QStringLiteral("defaultValue"), defaultValue },
            { QStringLiteral("choices"), text(s->choices).split(QLatin1Char(','), Qt::SkipEmptyParts) },
            { QStringLiteral("help"), text(s->help) },
            { QStringLiteral("applies"), QString::fromLatin1(applies[std::clamp(int(s->applies), 0, 2)]) },
            { QStringLiteral("error"), text(s->error) },
        };
    }
    return out;
}

bool HubLink::setHubSetting(const QString &name, const QVariant &value)
{
    const auto it = m_settings.constFind(name);
    if (!m_present || it == m_settings.cend() || it->applies == hub::HubSettingApplies::Learned)
        return false;
    double number = 0;
    QString words;
    if (it->kind == hub::HubSettingKind::Text)
        words = value.toString().trimmed();
    else if (it->kind == hub::HubSettingKind::Switch)
        number = value.toBool() ? 1 : 0;
    else
        number = std::round(value.toDouble());
    return m_bus.sendSetting(clientName(), name.toStdString(), number, words.toStdString());
}

bool HubLink::removeLink(const QString &id)
{
    hub::AvLinkRecord l;
    l.id = id.toStdString();
    return m_present && m_bus.sendAvLink(clientName(), hub::AvLinkAction::Remove, l);
}

QVariantList HubLink::groups() const
{
    QList<const hub::LightGroupRecord *> list;
    for (const hub::LightGroupRecord &g : m_groups)
        list << &g;
    std::sort(list.begin(), list.end(), [](const hub::LightGroupRecord *a, const hub::LightGroupRecord *b) {
        return QString::localeAwareCompare(text(a->name), text(b->name)) < 0;
    });
    QVariantList out;
    for (const hub::LightGroupRecord *g : list) {
        QStringList lights;
        for (const std::string &id : g->lights)
            lights << serialOfDevice(id);
        out << QVariantMap{
            { QStringLiteral("id"), text(g->id) },
            { QStringLiteral("name"), text(g->name) },
            { QStringLiteral("lights"), lights },
        };
    }
    return out;
}

bool HubLink::putGroup(const QString &id, const QString &name, const QStringList &serials)
{
    hub::LightGroupRecord g;
    g.id = (id.isEmpty() ? QStringLiteral("group-") + QUuid::createUuid().toString(QUuid::Id128).left(12) : id).toStdString();
    g.name = name.trimmed().left(32).toStdString();
    for (const QString &serial : serials)
        g.lights.push_back(("lifx-" + QString(serial).remove(QLatin1Char(':')).toLower()).toStdString());
    return m_bus.isOpen() && !g.name.empty() && m_bus.sendGroup(clientName(), hub::GroupAction::Put, g);
}

void HubLink::removeGroup(const QString &id)
{
    hub::LightGroupRecord g;
    g.id = id.toStdString();
    if (m_bus.isOpen() && !id.isEmpty())
        m_bus.sendGroup(clientName(), hub::GroupAction::Remove, g);
}

void HubLink::groupOn(const QString &id)
{
    hub::LightGroupRecord g;
    g.id = id.toStdString();
    if (m_bus.isOpen() && !id.isEmpty())
        m_bus.sendGroup(clientName(), hub::GroupAction::On, g);
}

void HubLink::groupOff(const QString &id)
{
    hub::LightGroupRecord g;
    g.id = id.toStdString();
    if (m_bus.isOpen() && !id.isEmpty())
        m_bus.sendGroup(clientName(), hub::GroupAction::Off, g);
}

QVariantList HubLink::holds() const
{
    QVariantList out;
    for (const hub::HoldRecord &h : m_holds) {
        QStringList lights;
        for (const std::string &id : h.lights)
            lights << serialOfDevice(id);
        out << QVariantMap{
            { QStringLiteral("id"), text(h.id) },
            { QStringLiteral("kind"), text(h.kind) },
            { QStringLiteral("sourceId"), text(h.sourceId) },
            { QStringLiteral("name"), text(h.name) },
            { QStringLiteral("lights"), lights },
            { QStringLiteral("since"), qint64(h.since) },
        };
    }
    return out;
}

QVariantMap HubLink::energyHistory() const
{
    QVariantMap out;
    for (const hub::EnergyHistoryRecord &h : m_energyHistory) {
        QVariantList periods;
        for (const hub::EnergyPeriodRecord &p : h.periods) {
            QVariantMap kinds;
            for (const auto &[kind, wh] : p.kinds) {
                const QString key = kind == "appletv" ? QStringLiteral("tv") : text(kind);   // the TV's system
                kinds[key] = kinds.value(key).toDouble() + wh / 1000.0;
            }
            periods << QVariantMap{
                { QStringLiteral("start"), qint64(p.start) },
                { QStringLiteral("kwh"), p.wh / 1000.0 },
                { QStringLiteral("kinds"), kinds },
            };
        }
        out[text(h.range)] = QVariantMap{
            { QStringLiteral("by"), text(h.by) },
            { QStringLiteral("periods"), periods },
            { QStringLiteral("updated"), qint64(h.updated) },
        };
    }
    return out;
}

bool HubLink::isHeld(const QString &kind, const QString &sourceId) const
{
    return m_holds.contains(kind + QLatin1Char(':') + sourceId);
}

bool HubLink::holdScene(const QString &sceneId)
{
    return m_bus.isOpen() && m_bus.sendHold(clientName(), hub::HoldAction::Take, "scene", sceneId.toStdString());
}

void HubLink::sceneOff(const QString &sceneId)
{
    if (m_bus.isOpen() && !sceneId.isEmpty())
        m_bus.sendHold(clientName(), hub::HoldAction::Release, "scene", sceneId.toStdString());
}

bool HubLink::startTimer(const QString &label, qint64 ms)
{
    return m_bus.isOpen()
           && m_bus.sendTimer(clientName(), hub::TimerAction::Start, std::string(), label.trimmed().toStdString(), ms);
}

void HubLink::pauseTimer(const QString &id)
{
    if (m_bus.isOpen())
        m_bus.sendTimer(clientName(), hub::TimerAction::Pause, id.toStdString(), std::string(), 0);
}

void HubLink::resumeTimer(const QString &id)
{
    if (m_bus.isOpen())
        m_bus.sendTimer(clientName(), hub::TimerAction::Resume, id.toStdString(), std::string(), 0);
}

void HubLink::addToTimer(const QString &id, qint64 ms)
{
    if (m_bus.isOpen())
        m_bus.sendTimer(clientName(), hub::TimerAction::Add, id.toStdString(), std::string(), ms);
}

void HubLink::cancelTimer(const QString &id)
{
    if (m_bus.isOpen())
        m_bus.sendTimer(clientName(), hub::TimerAction::Cancel, id.toStdString(), std::string(), 0);
}

void HubLink::dismissTimer(const QString &id)
{
    if (m_bus.isOpen())
        m_bus.sendTimer(clientName(), hub::TimerAction::Dismiss, id.toStdString(), std::string(), 0);
}

QVariantList HubLink::weather() const
{
    QList<const hub::WeatherRecord *> list;
    for (const hub::WeatherRecord &w : m_weather)
        list << &w;
    std::sort(list.begin(), list.end(), [](const hub::WeatherRecord *a, const hub::WeatherRecord *b) {
        return a->isHome != b->isHome ? a->isHome : a->order < b->order;
    });
    QVariantList out;
    for (const hub::WeatherRecord *w : list) {
        QVariantList hours;
        for (const hub::WeatherHourRecord &h : w->hours) {
            hours << QVariantMap{ { QStringLiteral("time"), qint64(h.time) },
                                  { QStringLiteral("temperature"), h.temperature },
                                  { QStringLiteral("code"), h.code },
                                  { QStringLiteral("precipChance"), h.precipChance } };
        }
        QVariantList days;
        for (const hub::WeatherDayRecord &d : w->days) {
            days << QVariantMap{ { QStringLiteral("date"), qint64(d.date) },
                                 { QStringLiteral("high"), d.high },
                                 { QStringLiteral("low"), d.low },
                                 { QStringLiteral("code"), d.code },
                                 { QStringLiteral("precipChance"), d.precipChance },
                                 { QStringLiteral("sunrise"), qint64(d.sunrise) },
                                 { QStringLiteral("sunset"), qint64(d.sunset) } };
        }
        out << QVariantMap{
            { QStringLiteral("id"), text(w->id) },
            { QStringLiteral("name"), text(w->name) },
            { QStringLiteral("region"), text(w->region) },
            { QStringLiteral("isHome"), w->isHome },
            { QStringLiteral("unit"), text(w->unit) },
            { QStringLiteral("temperature"), w->temperature },
            { QStringLiteral("feelsLike"), w->feelsLike },
            { QStringLiteral("humidity"), w->humidity },
            { QStringLiteral("windSpeed"), w->windSpeed },
            { QStringLiteral("windDirection"), w->windDirection },
            { QStringLiteral("code"), w->code },
            { QStringLiteral("isDay"), w->isDay },
            { QStringLiteral("utcOffset"), w->utcOffset },
            { QStringLiteral("hours"), hours },
            { QStringLiteral("days"), days },
            { QStringLiteral("updated"), qint64(w->updated) },
            { QStringLiteral("error"), text(w->error) },
        };
    }
    return out;
}

QVariantMap HubLink::weatherSearch() const
{
    QVariantList results;
    if (m_weatherSearch) {
        for (const hub::WeatherFoundRecord &f : m_weatherSearch->results) {
            results << QVariantMap{ { QStringLiteral("name"), text(f.name) },
                                    { QStringLiteral("region"), text(f.region) },
                                    { QStringLiteral("latitude"), f.latitude },
                                    { QStringLiteral("longitude"), f.longitude },
                                    { QStringLiteral("timeZone"), text(f.timeZone) } };
        }
    }
    return {
        { QStringLiteral("text"), m_weatherSearch ? text(m_weatherSearch->text) : QString() },
        { QStringLiteral("results"), results },
        { QStringLiteral("error"), m_weatherSearch ? text(m_weatherSearch->error) : QString() },
        { QStringLiteral("busy"), m_searchBusy || (m_weatherSearch && m_weatherSearch->busy) },
    };
}

void HubLink::weatherSearchFor(const QString &query)
{
    m_searchText = query.trimmed();
    m_searchBusy = m_present && !m_searchText.isEmpty()
                   && m_bus.sendWeather(clientName(), hub::WeatherAction::Search, {}, {}, 0, m_searchText.toStdString());
    if (m_searchText.isEmpty())
        m_bus.sendWeather(clientName(), hub::WeatherAction::Search, {}, {}, 0, {});
    emit weatherSearchChanged();
}

void HubLink::weatherAdd(const QVariantMap &found)
{
    const hub::WeatherFoundRecord place{ found.value(QStringLiteral("name")).toString().toStdString(),
                                         found.value(QStringLiteral("region")).toString().toStdString(),
                                         found.value(QStringLiteral("latitude")).toDouble(),
                                         found.value(QStringLiteral("longitude")).toDouble(),
                                         found.value(QStringLiteral("timeZone")).toString().toStdString() };
    if (m_present)
        m_bus.sendWeather(clientName(), hub::WeatherAction::Add, {}, place, 0, {});
}

void HubLink::weatherRemove(const QString &id)
{
    if (m_present)
        m_bus.sendWeather(clientName(), hub::WeatherAction::Remove, id.toStdString(), {}, 0, {});
}

void HubLink::weatherMove(const QString &id, int order)
{
    if (m_present)
        m_bus.sendWeather(clientName(), hub::WeatherAction::Move, id.toStdString(), {}, order, {});
}

bool HubLink::sendTv(const QString &id, hub::TvAction action, bool on, const QString &text)
{
    return m_present
           && m_bus.sendTv(clientName(), id.toStdString(), action, on,
                           text.toStdString());
}

bool HubLink::tvPower(const QString &id, bool on)
{
    return sendTv(id, hub::TvAction::Power, on, QString());
}

bool HubLink::tvKey(const QString &id, const QString &key)
{
    return sendTv(id, hub::TvAction::Key, false, key);
}

bool HubLink::tvApp(const QString &id, const QString &appId)
{
    return sendTv(id, hub::TvAction::App, false, appId);
}

bool HubLink::tvInput(const QString &id, const QString &input)
{
    return sendTv(id, hub::TvAction::Input, false, input);
}

bool HubLink::tvPair(const QString &id)
{
    return sendTv(id, hub::TvAction::Pair, false, QString());
}

bool HubLink::tvForget(const QString &id)
{
    return sendTv(id, hub::TvAction::Forget, false, QString());
}

bool HubLink::tvPin(const QString &id, const QString &pin)
{
    return sendTv(id, hub::TvAction::Pin, false, pin);
}

QVariantList HubLink::schedules() const
{
    QList<const hub::ScheduleRecord *> list;
    for (const hub::ScheduleRecord &s : m_schedules)
        list << &s;
    // Soonest first; ones that won't run (disabled, no days) after, by name.
    std::sort(list.begin(), list.end(), [](const hub::ScheduleRecord *a, const hub::ScheduleRecord *b) {
        if ((a->nextOn == 0) != (b->nextOn == 0))
            return a->nextOn != 0;
        if (a->nextOn != b->nextOn)
            return a->nextOn < b->nextOn;
        return QString::compare(text(a->name), text(b->name), Qt::CaseInsensitive) < 0;
    });
    QVariantList out;
    for (const hub::ScheduleRecord *s : list)
        out << scheduleMap(*s);
    return out;
}

QVariantMap HubLink::place() const
{
    return {
        { QStringLiteral("known"), m_place.known },
        { QStringLiteral("latitude"), m_place.latitude },
        { QStringLiteral("longitude"), m_place.longitude },
        { QStringLiteral("timeZone"), text(m_place.timeZone) },
        { QStringLiteral("label"), text(m_place.label) },
        { QStringLiteral("sunrise"), double(m_place.sunrise) },
        { QStringLiteral("sunset"), double(m_place.sunset) },
        { QStringLiteral("dawn"), double(m_place.dawn) },
        { QStringLiteral("dusk"), double(m_place.dusk) },
    };
}

bool HubLink::saveSchedule(const QVariantMap &schedule)
{
    return m_present && m_bus.sendSchedule(("Lumen Home on " + QSysInfo::machineHostName()).toStdString(), scheduleRecord(schedule), false);
}

bool HubLink::removeSchedule(const QString &id)
{
    hub::ScheduleRecord s;
    s.id = id.toStdString();
    return m_present && m_bus.sendSchedule(("Lumen Home on " + QSysInfo::machineHostName()).toStdString(), s, true);
}

bool HubLink::sendScene(hub::SceneAction action, const hub::SceneRecord &scene, const std::vector<std::string> &rooms)
{
    return keepsScenes() && m_bus.sendScene(("Lumen Home on " + QSysInfo::machineHostName()).toStdString(), action, scene, rooms);
}

bool HubLink::setPlace(double latitude, double longitude, const QString &timeZone, const QString &label)
{
    hub::PlaceRecord p;
    p.known = true;
    p.latitude = latitude;
    p.longitude = longitude;
    p.timeZone = timeZone.toStdString();
    p.label = label.left(64).toStdString();
    return m_present && m_bus.sendPlace(("Lumen Home on " + QSysInfo::machineHostName()).toStdString(), p);
}

QString HubLink::newScheduleId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace lumen
