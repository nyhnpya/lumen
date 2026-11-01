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
    m_sweepTimer.setInterval(20);
    connect(&m_sweepTimer, &QTimer::timeout, this, &Discovery::sweepTick);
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

QList<QHostAddress> Discovery::hostsIn(const QString &range, int maxHosts)
{
    const QPair<QHostAddress, int> subnet = range.contains(QLatin1Char('/'))
        ? QHostAddress::parseSubnet(range.trimmed()) : qMakePair(QHostAddress(range.trimmed()), 32);
    bool ok = false;
    const quint32 base = subnet.first.toIPv4Address(&ok);
    if (!ok || subnet.second < 0 || subnet.second > 32)
        return {};

    const int prefix = subnet.second;
    const quint64 size = quint64(1) << (32 - prefix);
    const quint32 network = prefix == 0 ? 0 : base & (~quint32(0) << (32 - prefix));
    // Skip the network and broadcast addresses, except for /31 and /32 where every address is a host.
    const quint64 first = prefix < 31 ? 1 : 0, last = prefix < 31 ? size - 2 : size - 1;
    if (last - first + 1 > quint64(maxHosts))
        return {};

    QList<QHostAddress> hosts;
    for (quint64 i = first; i <= last; ++i)
        hosts << QHostAddress(quint32(network + i));
    return hosts;
}

// This machine's IPv4 subnets. One wider than the sweep allows is narrowed to the /24 around us.
QString Discovery::localSubnets() const
{
    QStringList subnets;
    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning) || (flags & QNetworkInterface::IsLoopBack))
            continue;
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol || entry.ip().isLinkLocal())
                continue;
            int prefix = entry.prefixLength();
            if (prefix < 32 && (quint64(1) << (32 - prefix)) - 2 > quint64(m_sweepMaxHosts))
                prefix = 24;
            const quint32 network = entry.ip().toIPv4Address() & (~quint32(0) << (32 - prefix));
            const QString cidr = QHostAddress(network).toString() + QLatin1Char('/') + QString::number(prefix);
            if (!subnets.contains(cidr))
                subnets << cidr;
        }
    }
    return subnets.join(QStringLiteral(", "));
}

bool Discovery::sweep(const QString &range)
{
    const QStringList ranges = (range.trimmed().isEmpty() ? localSubnets() : range)
                                   .split(QLatin1Char(','), Qt::SkipEmptyParts);
    QList<QHostAddress> hosts;
    for (const QString &r : ranges) {
        const QList<QHostAddress> part = hostsIn(r, m_sweepMaxHosts - int(hosts.size()));
        if (part.isEmpty()) {
            m_sweepError = tr("“%1” isn't an IPv4 address or CIDR range of at most %2 hosts.")
                               .arg(r.trimmed()).arg(m_sweepMaxHosts);
            emit sweepChanged();
            return false;
        }
        hosts += part;
    }
    if (hosts.isEmpty()) {
        m_sweepError = tr("No network to sweep.");
        emit sweepChanged();
        return false;
    }
    m_sweepError.clear();
    m_sweepHosts = hosts;
    m_sweepNext = 0;
    m_sweepTimer.start();
    emit sweepChanged();
    return true;
}

void Discovery::stopSweep()
{
    m_sweepTimer.stop();
    m_sweepNext = m_sweepHosts.size();
    emit sweepChanged();
}

void Discovery::sweepTick()
{
    // Spread the configured rate over the 20 ms ticks, at least one host per tick.
    const int perTick = qMax(1, m_sweepRate * m_sweepTimer.interval() / 1000);
    for (int i = 0; i < perTick && m_sweepNext < m_sweepHosts.size(); ++i)
        m_client->broadcast({ m_sweepHosts.at(m_sweepNext++), kDefaultPort }, +MessageType::GetService);
    if (m_sweepNext >= m_sweepHosts.size())
        m_sweepTimer.stop();
    emit sweepChanged();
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
