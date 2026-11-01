#include "DeviceManager.h"

#include <QStringList>

#include <algorithm>
#include <cmath>

namespace lumen {

using namespace lifx;

namespace {
constexpr int kWifiPollMs = 60'000;

quint16 toWord(double fraction) { return static_cast<quint16>(std::lround(std::clamp(fraction, 0.0, 1.0) * 65535)); }
}

DeviceManager::DeviceManager(LanClient *client, Discovery *discovery, QObject *parent)
    : QObject(parent)
    , m_client(client)
    , m_discovery(discovery)
{
    m_clock.start();
    m_pollTimer.setInterval(250);
    connect(&m_pollTimer, &QTimer::timeout, this, &DeviceManager::pollTick);
    m_pollTimer.start();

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
void DeviceManager::onPacket(const Packet &packet)
{
    if (Device *device = m_devices.value(serialToString(packet.header.target)))
        device->m_lastSeen = QDateTime::currentDateTime();
}

void DeviceManager::query(Device *device, MessageType type, std::function<void(const QByteArray &)> apply,
                          LanClient::FailureHandler onFailure)
{
    LanClient::Request request;
    request.target = device->m_serial;
    request.endpoint = device->m_endpoint;
    request.type = +type;
    request.await = LanClient::Await::Response;
    request.onReply = [this, device, apply = std::move(apply)](const Packet &packet) {
        apply(packet.payload);
        markResponsive(device);
        emit device->changed();
    };
    request.onFailure = std::move(onFailure);
    m_client->send(std::move(request));
}

void DeviceManager::queryAll(Device *d)
{
    query(d, MessageType::GetVersion, [d](const QByteArray &p) {
        if (const auto v = decodeVersion(p))
            d->m_product = lookupProduct(v->vendor, v->product);
    });
    query(d, MessageType::GetHostFirmware, [d](const QByteArray &p) {
        if (const auto f = decodeHostFirmware(p))
            d->m_firmware = QStringLiteral("%1.%2").arg(f->major).arg(f->minor, 2, 10, QLatin1Char('0'));
    });
    query(d, MessageType::GetGroup, [d](const QByteArray &p) {
        if (const auto m = decodeMembership(p))
            d->m_group = *m;
    });
    query(d, MessageType::GetLocation, [d](const QByteArray &p) {
        if (const auto m = decodeMembership(p))
            d->m_location = *m;
    });
    queryLight(d);
    d->m_lastWifiPoll = m_clock.elapsed();
    query(d, MessageType::GetWifiInfo, [d](const QByteArray &p) {
        if (const auto rssi = decodeWifiRssi(p))
            d->m_rssi = *rssi;
    });
}

void DeviceManager::queryLight(Device *d)
{
    d->m_lastPolled = m_clock.elapsed();
    query(d, MessageType::LightGet, [d](const QByteArray &p) {
        if (const auto s = decodeLightState(p)) {
            d->m_color = s->color;
            d->m_powered = s->powered;
            d->m_label = s->label;
        }
    }, [this, d] { markMissed(d); });
}

void DeviceManager::pollTick()
{
    const qint64 now = m_clock.elapsed();
    for (Device *d : std::as_const(m_ordered)) {
        if (now - d->m_lastPolled >= m_pollIntervalMs)
            queryLight(d);
        if (d->m_online && now - d->m_lastWifiPoll >= kWifiPollMs) {
            d->m_lastWifiPoll = now;
            query(d, MessageType::GetWifiInfo, [d](const QByteArray &p) {
                if (const auto rssi = decodeWifiRssi(p))
                    d->m_rssi = *rssi;
            });
        }
    }
}

void DeviceManager::markResponsive(Device *d)
{
    d->m_missedPolls = 0;
    d->m_lastSeen = QDateTime::currentDateTime();
    if (!d->m_online) {
        d->m_online = true;
        emit d->changed();
    }
}

void DeviceManager::markMissed(Device *d)
{
    if (++d->m_missedPolls >= m_offlineThreshold && d->m_online) {
        d->m_online = false;
        emit d->changed();
    }
}

void DeviceManager::setPower(const QString &serial, bool on, int durationMs)
{
    Device *d = find(serial);
    if (!d)
        return;

    // Optimistic: show the change now, and re-read the bulb if it never confirms.
    d->m_powered = on;
    emit d->changed();

    LanClient::Request request;
    request.target = d->m_serial;
    request.endpoint = d->m_endpoint;
    request.type = +MessageType::LightSetPower;
    request.payload = encodeLightSetPower(on, static_cast<quint32>(durationMs));
    request.await = LanClient::Await::Ack;
    request.onReply = [this, d](const Packet &) { markResponsive(d); };
    request.onFailure = [this, d] { queryLight(d); };
    m_client->send(std::move(request));
}

void DeviceManager::setColor(const QString &serial, double hue, double saturation, double brightness,
                             int kelvin, int durationMs)
{
    Device *d = find(serial);
    if (!d)
        return;

    const double wrapped = std::fmod(std::fmod(hue, 360.0) + 360.0, 360.0);
    d->m_color = { static_cast<quint16>(std::lround(wrapped / 360.0 * 65535)) , toWord(saturation),
                   toWord(brightness), static_cast<quint16>(std::clamp(kelvin, 1500, 9000)) };
    emit d->changed();

    LanClient::Request request;
    request.target = d->m_serial;
    request.endpoint = d->m_endpoint;
    request.type = +MessageType::LightSetColor;
    request.payload = encodeSetColor(d->m_color, static_cast<quint32>(durationMs));
    request.await = LanClient::Await::Ack;
    request.onReply = [this, d](const Packet &) { markResponsive(d); };
    request.onFailure = [this, d] { queryLight(d); };
    m_client->send(std::move(request));
}

void DeviceManager::setLabel(const QString &serial, const QString &label)
{
    Device *d = find(serial);
    if (!d)
        return;

    LanClient::Request request;
    request.target = d->m_serial;
    request.endpoint = d->m_endpoint;
    request.type = +MessageType::SetLabel;
    request.payload = encodeLabel(label);
    request.await = LanClient::Await::Response;
    request.onReply = [this, d](const Packet &packet) {
        if (const auto confirmed = decodeLabel(packet.payload))
            d->m_label = *confirmed;
        markResponsive(d);
        emit d->changed();
    };
    m_client->send(std::move(request));
}

void DeviceManager::refresh(const QString &serial)
{
    if (Device *d = find(serial))
        queryAll(d);
}

} // namespace lumen
