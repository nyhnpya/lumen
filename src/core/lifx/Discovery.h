#pragma once

#include "LanClient.h"

#include <QList>
#include <QObject>
#include <QTimer>

namespace lumen::lifx {

// Finds devices by sending GetService to every IPv4 broadcast address, plus any unicast
// targets (bulbs on another subnet, or simulated bulbs on localhost).
class Discovery : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool sweeping READ sweeping NOTIFY sweepChanged)
    Q_PROPERTY(int sweepDone READ sweepDone NOTIFY sweepChanged)
    Q_PROPERTY(int sweepTotal READ sweepTotal NOTIFY sweepChanged)
    Q_PROPERTY(QString sweepError READ sweepError NOTIFY sweepChanged)

public:
    explicit Discovery(LanClient *client, QObject *parent = nullptr);

    void setBroadcastEnabled(bool enabled) { m_broadcast = enabled; }
    void addScanTarget(const Endpoint &endpoint) { m_targets.append(endpoint); }
    void setInterval(int ms) { m_timer.setInterval(ms); }

    void start();
    void stop() { m_timer.stop(); }
    Q_INVOKABLE void scanNow();

    // Sweep: GetService to every host in a range, for devices that broadcasts don't reach (another
    // subnet, or a network that filters broadcast). `range` is CIDR ("192.168.20.0/24") or one
    // address; empty means this machine's own subnets. Returns false, with sweepError set, when the
    // range is malformed or larger than the configured maximum.
    Q_INVOKABLE bool sweep(const QString &range = {});
    Q_INVOKABLE void stopSweep();
    Q_INVOKABLE QString localSubnets() const;   // what an empty range sweeps, for display
    void setSweepRate(int hostsPerSecond) { m_sweepRate = hostsPerSecond; }
    void setSweepMaxHosts(int hosts) { m_sweepMaxHosts = hosts; }
    bool sweeping() const { return m_sweepNext < m_sweepHosts.size(); }
    int sweepDone() const { return int(m_sweepNext); }
    int sweepTotal() const { return int(m_sweepHosts.size()); }
    QString sweepError() const { return m_sweepError; }

    // Hosts in a CIDR range or a single address, without network and broadcast addresses for
    // prefixes shorter than /31. Empty when malformed or more than `maxHosts`.
    static QList<QHostAddress> hostsIn(const QString &range, int maxHosts);

    // Broadcast addresses of the active IPv4 interfaces, plus 255.255.255.255.
    static QList<QHostAddress> broadcastAddresses();

    // Parses "host", "host:port" or "host:first-last" (a port range). Empty list if malformed.
    static QList<Endpoint> parseScanTarget(const QString &text);

signals:
    void deviceSeen(const lumen::lifx::Serial &serial, const lumen::lifx::Endpoint &endpoint);
    void sweepChanged();

private:
    void onPacket(const Packet &packet, const QHostAddress &from, quint16 port);

    LanClient *m_client;
    QTimer m_timer;
    bool m_broadcast = true;
    QList<Endpoint> m_targets;

    void sweepTick();
    QList<QHostAddress> m_sweepHosts;
    qsizetype m_sweepNext = 0;
    int m_sweepRate = 100;
    int m_sweepMaxHosts = 1024;
    QString m_sweepError;
    QTimer m_sweepTimer;
};

} // namespace lumen::lifx
