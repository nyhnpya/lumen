#pragma once

#include "Packet.h"

#include <QElapsedTimer>
#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QQueue>
#include <QTimer>

#include <functional>

class QUdpSocket;

namespace lumen::lifx {

struct Endpoint
{
    QHostAddress address;
    quint16 port = kDefaultPort;

    bool operator==(const Endpoint &) const = default;
};

// Owns the UDP socket and everything about getting a message to one bulb and its reply back:
// sequence numbers, per-device pacing (LIFX bulbs drop traffic above ~20 msg/s), retries, and
// matching replies to requests.
class LanClient : public QObject
{
    Q_OBJECT

public:
    enum class Await { Nothing, Ack, Response };

    using ReplyHandler = std::function<void(const Packet &)>;
    using FailureHandler = std::function<void()>;

    struct Request
    {
        Serial target{};
        Endpoint endpoint;
        quint16 type = 0;
        QByteArray payload;
        Await await = Await::Response;
        ReplyHandler onReply;
        FailureHandler onFailure;
        int retries = 3;
        int timeoutMs = 250;     // first attempt; doubles on each retry
    };

    explicit LanClient(QObject *parent = nullptr);

    bool bind(quint16 port = 0);
    quint16 localPort() const;
    quint32 source() const { return m_source; }

    // Minimum gap between messages to the same device. Default 50 ms (20 msg/s).
    void setMinInterval(int ms) { m_minIntervalMs = ms; }

    void send(Request request);

    // Untargeted message to every device behind `endpoint`: a broadcast address, or one host when
    // sweeping. Paced per destination address.
    void broadcast(const Endpoint &endpoint, quint16 type, const QByteArray &payload = {});

    int pendingCount() const { return m_pending.size(); }

    // Drops everything queued or awaiting a reply for `target`, without calling its handlers.
    void cancel(const Serial &target);

signals:
    void packetSent(const lumen::lifx::Header &header, const QHostAddress &to, quint16 port, int bytes);
    void packetReceived(const lumen::lifx::Packet &packet, const QHostAddress &from, quint16 port);
    void requestFailed(const lumen::lifx::Serial &target, quint16 type);

private:
    struct Pending
    {
        Request request;
        quint8 sequence = 0;
        int attempt = 0;
        qint64 deadline = 0;
    };

    struct Outgoing
    {
        quint64 pendingKey = 0;   // 0 for fire-and-forget
        Endpoint endpoint;
        QByteArray datagram;
        Header header;
    };

    struct Lane
    {
        QQueue<Outgoing> queue;
        qint64 nextSlot = 0;
        bool armed = false;
    };

    static quint64 serialKey(const Serial &s);
    static quint64 pendingKey(const Serial &s, quint8 sequence) { return (serialKey(s) << 8) | sequence; }

    quint8 nextSequence(const Serial &target);
    void enqueue(quint64 lane, Outgoing out, bool front = false);
    void pump(quint64 lane);
    void transmit(const Outgoing &out);
    void onReadyRead();
    void checkTimeouts();

    QUdpSocket *m_socket;
    quint32 m_source;
    int m_minIntervalMs = 50;
    QElapsedTimer m_clock;
    QTimer m_timeoutTimer;
    QHash<quint64, quint8> m_sequences;
    QHash<quint64, Pending> m_pending;
    QHash<quint64, Lane> m_lanes;
};

} // namespace lumen::lifx
