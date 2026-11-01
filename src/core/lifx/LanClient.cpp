#include "LanClient.h"
#include "Messages.h"

#include <QNetworkDatagram>
#include <QRandomGenerator>
#include <QUdpSocket>

namespace lumen::lifx {

namespace {
// Untargeted messages are paced per destination address. Serial keys use 48 bits, so setting the
// top bit keeps these lanes apart from per-device ones.
quint64 addressLane(const Endpoint &e)
{
    bool ok = false;
    const quint32 v4 = e.address.toIPv4Address(&ok);
    return (quint64(1) << 63) | (quint64(ok ? v4 : qHash(e.address)) << 16) | e.port;
}
}

LanClient::LanClient(QObject *parent)
    : QObject(parent)
    , m_socket(new QUdpSocket(this))
    // Sources 0 and 1 make devices broadcast their replies, so stay above them.
    , m_source(QRandomGenerator::global()->bounded(2u, 0xFFFFFFFFu))
{
    m_clock.start();
    m_timeoutTimer.setInterval(20);
    connect(&m_timeoutTimer, &QTimer::timeout, this, &LanClient::checkTimeouts);
    connect(m_socket, &QUdpSocket::readyRead, this, &LanClient::onReadyRead);
}

bool LanClient::bind(quint16 port)
{
    return m_socket->bind(QHostAddress::AnyIPv4, port, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
}

quint16 LanClient::localPort() const
{
    return m_socket->localPort();
}

quint64 LanClient::serialKey(const Serial &s)
{
    quint64 key = 0;
    for (quint8 b : s)
        key = (key << 8) | b;
    return key;
}

quint8 LanClient::nextSequence(const Serial &target)
{
    quint8 &seq = m_sequences[serialKey(target)];
    // Skip any sequence still in flight to this device, so a late reply can't match the wrong request.
    for (int i = 0; i < 256; ++i) {
        seq = static_cast<quint8>(seq + 1);
        if (!m_pending.contains(pendingKey(target, seq)))
            break;
    }
    return seq;
}

void LanClient::send(Request request)
{
    Header header;
    header.source = m_source;
    header.target = request.target;
    header.type = request.type;
    header.sequence = nextSequence(request.target);
    header.ackRequired = request.await == Await::Ack;
    header.resRequired = request.await == Await::Response;

    Outgoing out;
    out.endpoint = request.endpoint;
    out.datagram = encode(header, request.payload);
    out.header = decode(out.datagram)->header;

    if (request.await != Await::Nothing) {
        out.pendingKey = pendingKey(request.target, header.sequence);
        m_pending.insert(out.pendingKey, Pending{ std::move(request), header.sequence, 0, 0 });
    }
    enqueue(serialKey(header.target), std::move(out));
}

void LanClient::broadcast(const Endpoint &endpoint, quint16 type, const QByteArray &payload)
{
    Header header;
    header.source = m_source;
    header.type = type;
    header.sequence = nextSequence(Serial{});

    Outgoing out;
    out.endpoint = endpoint;
    out.datagram = encode(header, payload);
    out.header = decode(out.datagram)->header;
    enqueue(addressLane(endpoint), std::move(out));
}

void LanClient::cancel(const Serial &target)
{
    const quint64 key = serialKey(target);
    m_pending.removeIf([key](const auto &it) { return (it.key() >> 8) == key; });
    if (auto lane = m_lanes.find(key); lane != m_lanes.end())
        lane->queue.clear();
}

void LanClient::enqueue(quint64 laneKey, Outgoing out, bool front)
{
    Lane &lane = m_lanes[laneKey];
    if (front)
        lane.queue.prepend(std::move(out));
    else
        lane.queue.enqueue(std::move(out));
    pump(laneKey);
}

void LanClient::pump(quint64 laneKey)
{
    Lane &lane = m_lanes[laneKey];
    if (lane.armed || lane.queue.isEmpty())
        return;

    const qint64 now = m_clock.elapsed();
    if (now < lane.nextSlot) {
        lane.armed = true;
        QTimer::singleShot(lane.nextSlot - now, this, [this, laneKey] {
            m_lanes[laneKey].armed = false;
            pump(laneKey);
        });
        return;
    }

    Outgoing out = lane.queue.dequeue();
    lane.nextSlot = now + m_minIntervalMs;
    const bool more = !lane.queue.isEmpty();

    // transmit() emits packetSent; a slot may send() and grow m_lanes, so `lane` is dead after this.
    transmit(out);

    if (more)
        pump(laneKey);
}

void LanClient::transmit(const Outgoing &out)
{
    if (out.pendingKey) {
        auto it = m_pending.find(out.pendingKey);
        if (it == m_pending.end())
            return;   // answered while this retry sat in the queue
        it->deadline = m_clock.elapsed() + (qint64(it->request.timeoutMs) << it->attempt);
        if (!m_timeoutTimer.isActive())
            m_timeoutTimer.start();
    }
    m_socket->writeDatagram(out.datagram, out.endpoint.address, out.endpoint.port);
    emit packetSent(out.header, out.endpoint.address, out.endpoint.port, out.datagram.size());
}

void LanClient::onReadyRead()
{
    while (m_socket->hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_socket->receiveDatagram();
        const auto packet = decode(datagram.data());
        if (!packet)
            continue;

        emit packetReceived(*packet, datagram.senderAddress(), static_cast<quint16>(datagram.senderPort()));

        if (packet->header.source != m_source)
            continue;

        const quint64 key = pendingKey(packet->header.target, packet->header.sequence);
        auto it = m_pending.find(key);
        if (it == m_pending.end())
            continue;

        // Broadcasts and per-device requests share the 8-bit sequence space, so a reply to a
        // broadcast can carry the same (target, sequence) as a pending request. Check the type too.
        const quint16 type = packet->header.type;
        if (it->request.await == Await::Ack) {
            if (type != +MessageType::Acknowledgement)
                continue;
        } else {
            const quint16 expected = expectedReply(it->request.type);
            const bool matches = expected ? type == expected : type != +MessageType::Acknowledgement;
            if (!matches && type != +MessageType::StateUnhandled)
                continue;
        }

        ReplyHandler handler = std::move(it->request.onReply);
        m_pending.erase(it);
        if (handler)
            handler(*packet);
    }
}

void LanClient::checkTimeouts()
{
    const qint64 now = m_clock.elapsed();
    QList<quint64> expired;
    for (auto it = m_pending.cbegin(); it != m_pending.cend(); ++it) {
        if (it->deadline && it->deadline <= now)
            expired << it.key();
    }

    for (quint64 key : expired) {
        Pending &p = m_pending[key];
        if (p.attempt < p.request.retries) {
            ++p.attempt;
            p.deadline = 0;   // re-armed when the retry actually leaves the queue
            Header header;
            header.source = m_source;
            header.target = p.request.target;
            header.type = p.request.type;
            header.sequence = p.sequence;
            header.ackRequired = p.request.await == Await::Ack;
            header.resRequired = p.request.await == Await::Response;
            Outgoing out{ key, p.request.endpoint, encode(header, p.request.payload), {} };
            out.header = decode(out.datagram)->header;
            enqueue(serialKey(p.request.target), std::move(out), true);
        } else {
            Pending failed = m_pending.take(key);
            emit requestFailed(failed.request.target, failed.request.type);
            if (failed.request.onFailure)
                failed.request.onFailure();
        }
    }

    if (m_pending.isEmpty())
        m_timeoutTimer.stop();
}

} // namespace lumen::lifx
