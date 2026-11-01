#include "Discovery.h"
#include "Messages.h"

#include <QNetworkInterface>
#include <QStringList>

namespace lumen::lifx {

Discovery::Discovery(LanClient *client, QObject *parent)
    : QObject(parent)
    , m_client(client)
{
    m_timer.setInterval(30'000);
    connect(&m_timer, &QTimer::timeout, this, &Discovery::scanNow);
    connect(m_client, &LanClient::packetReceived, this, &Discovery::onPacket);
}

void Discovery::start()
{
    // UDP is lossy and a bulb can miss one broadcast, so open with a short burst.
    scanNow();
    QTimer::singleShot(400, this, &Discovery::scanNow);
    QTimer::singleShot(1200, this, &Discovery::scanNow);
    m_timer.start();
}

void Discovery::scanNow()
{
    if (m_broadcast) {
        for (const QHostAddress &address : broadcastAddresses())
            m_client->broadcast({ address, kDefaultPort }, +MessageType::GetService);
    }
    for (const Endpoint &target : m_targets)
        m_client->broadcast(target, +MessageType::GetService);
}

QList<QHostAddress> Discovery::broadcastAddresses()
{
    QList<QHostAddress> result{ QHostAddress::Broadcast };
    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning)
            || (flags & QNetworkInterface::IsLoopBack) || !(flags & QNetworkInterface::CanBroadcast))
            continue;
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !entry.broadcast().isNull()
                && !result.contains(entry.broadcast()))
                result << entry.broadcast();
        }
    }
    return result;
}

QList<Endpoint> Discovery::parseScanTarget(const QString &text)
{
    const QStringList hostAndPorts = text.split(QLatin1Char(':'));
    const QHostAddress host(hostAndPorts.value(0));
    if (host.isNull() || hostAndPorts.size() > 2)
        return {};
    if (hostAndPorts.size() == 1)
        return { { host, kDefaultPort } };

    const QStringList range = hostAndPorts.at(1).split(QLatin1Char('-'));
    bool okFirst = false, okLast = true;
    const uint first = range.value(0).toUInt(&okFirst);
    const uint last = range.size() == 2 ? range.at(1).toUInt(&okLast) : first;
    if (!okFirst || !okLast || range.size() > 2 || first == 0 || last < first || last > 65535 || last - first > 1024)
        return {};

    QList<Endpoint> result;
    for (uint port = first; port <= last; ++port)
        result.append({ host, static_cast<quint16>(port) });
    return result;
}

void Discovery::onPacket(const Packet &packet, const QHostAddress &from, quint16)
{
    if (packet.header.type != +MessageType::StateService)
        return;
    const auto service = decodeStateService(packet.payload);
    if (!service || service->service != 1)   // 1 = UDP; other services aren't for us
        return;

    // Replies to a broadcast arrive from an IPv4-mapped address on some platforms.
    QHostAddress address = from;
    bool ok = false;
    if (const quint32 v4 = from.toIPv4Address(&ok); ok)
        address = QHostAddress(v4);

    emit deviceSeen(packet.header.target, { address, static_cast<quint16>(service->port) });
}

} // namespace lumen::lifx
