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

public:
    explicit Discovery(LanClient *client, QObject *parent = nullptr);

    void setBroadcastEnabled(bool enabled) { m_broadcast = enabled; }
    void addScanTarget(const Endpoint &endpoint) { m_targets.append(endpoint); }
    void setInterval(int ms) { m_timer.setInterval(ms); }

    void start();
    void stop() { m_timer.stop(); }
    void scanNow();

    // Broadcast addresses of the active IPv4 interfaces, plus 255.255.255.255.
    static QList<QHostAddress> broadcastAddresses();

    // Parses "host", "host:port" or "host:first-last" (a port range). Empty list if malformed.
    static QList<Endpoint> parseScanTarget(const QString &text);

signals:
    void deviceSeen(const lumen::lifx::Serial &serial, const lumen::lifx::Endpoint &endpoint);

private:
    void onPacket(const Packet &packet, const QHostAddress &from, quint16 port);

    LanClient *m_client;
    QTimer m_timer;
    bool m_broadcast = true;
    QList<Endpoint> m_targets;
};

} // namespace lumen::lifx
