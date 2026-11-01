#include "FakeBulb.h"

#include <QDateTime>
#include <QNetworkDatagram>
#include <QUdpSocket>
#include <QtEndian>

namespace lumen::sim {

using namespace lifx;

FakeBulb::FakeBulb(const Serial &serial, QObject *parent)
    : QObject(parent)
    , m_socket(new QUdpSocket(this))
    , m_serial(serial)
{
    m_clock.start();
    connect(m_socket, &QUdpSocket::readyRead, this, &FakeBulb::onReadyRead);
}

bool FakeBulb::bind(const QHostAddress &address, quint16 port)
{
    return m_socket->bind(address, port);
}

Endpoint FakeBulb::endpoint() const
{
    return { m_socket->localAddress(), m_socket->localPort() };
}

void FakeBulb::onReadyRead()
{
    while (m_socket->hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_socket->receiveDatagram();
        m_arrivals << m_clock.elapsed();
        if (m_offline)
            continue;
        if (m_dropNext > 0) {
            --m_dropNext;
            continue;
        }
        const auto packet = decode(datagram.data());
        if (!packet)
            continue;

        // Real bulbs ignore messages addressed to someone else.
        const bool forUs = packet->header.tagged || packet->header.target == m_serial;
        if (forUs)
            handle(*packet, datagram.senderAddress(), static_cast<quint16>(datagram.senderPort()));
    }
}

void FakeBulb::reply(const Header &request, const QHostAddress &to, quint16 port, MessageType type,
                     const QByteArray &payload)
{
    Header h;
    h.source = request.source;
    h.target = m_serial;
    h.sequence = request.sequence;
    h.type = +type;
    m_socket->writeDatagram(encode(h, payload), to, port);
}

void FakeBulb::handle(const Packet &packet, const QHostAddress &from, quint16 port)
{
    const Header &h = packet.header;
    if (h.ackRequired)
        reply(h, from, port, MessageType::Acknowledgement, {});

    const auto type = static_cast<MessageType>(h.type);
    const bool isSet = type == MessageType::SetPower || type == MessageType::SetLabel
        || type == MessageType::SetLocation || type == MessageType::SetGroup
        || type == MessageType::LightSetColor || type == MessageType::LightSetPower
        || type == MessageType::LightSetWaveform || type == MessageType::SetReboot;

    // Apply sets first; then answer gets always, and sets only when a response was asked for.
    switch (m_ignoreSets && isSet ? MessageType::Acknowledgement : type) {
    case MessageType::SetPower:
    case MessageType::LightSetPower:
        if (const auto on = decodePowerLevel(packet.payload))
            m_state.powered = *on;
        break;
    case MessageType::SetLabel:
        if (const auto label = decodeLabel(packet.payload))
            m_state.label = *label;
        break;
    case MessageType::SetGroup:
        if (const auto m = decodeMembership(packet.payload))
            m_state.group = *m;
        break;
    case MessageType::SetLocation:
        if (const auto m = decodeMembership(packet.payload))
            m_state.location = *m;
        break;
    case MessageType::LightSetColor:
        if (const auto c = decodeSetColor(packet.payload))
            m_state.color = *c;
        break;
    case MessageType::LightSetWaveform:
        ++m_state.waveforms;   // transient, so the colour is unchanged afterwards
        break;
    case MessageType::SetReboot:
        ++m_state.reboots;
        break;
    default:
        break;
    }

    if (isSet && !h.resRequired)
        return;

    switch (type) {
    case MessageType::GetService:
        reply(h, from, port, MessageType::StateService, encodeStateService({ 1, m_socket->localPort() }));
        break;
    case MessageType::GetHostFirmware:
        reply(h, from, port, MessageType::StateHostFirmware,
              encodeHostFirmware({ 1'710'000'000'000'000'000ull, m_state.firmwareMajor, m_state.firmwareMinor }));
        break;
    case MessageType::GetWifiInfo:
        reply(h, from, port, MessageType::StateWifiInfo, encodeWifiInfo(m_state.signalMilliwatts));
        break;
    case MessageType::GetPower:
    case MessageType::SetPower:
        reply(h, from, port, MessageType::StatePower, encodePowerLevel(m_state.powered));
        break;
    case MessageType::GetLabel:
    case MessageType::SetLabel:
        reply(h, from, port, MessageType::StateLabel, encodeLabel(m_state.label));
        break;
    case MessageType::GetVersion:
        reply(h, from, port, MessageType::StateVersion, encodeVersion({ 1, m_state.product }));
        break;
    case MessageType::GetInfo: {
        const quint64 uptimeNs = quint64(m_clock.elapsed()) * 1'000'000 + 3ull * 86'400'000'000'000;   // "up 3 days"
        reply(h, from, port, MessageType::StateInfo,
              encodeInfo({ quint64(QDateTime::currentMSecsSinceEpoch()) * 1'000'000, uptimeNs, 0 }));
        break;
    }
    case MessageType::GetLocation:
    case MessageType::SetLocation:
        reply(h, from, port, MessageType::StateLocation, encodeMembership(m_state.location));
        break;
    case MessageType::GetGroup:
    case MessageType::SetGroup:
        reply(h, from, port, MessageType::StateGroup, encodeMembership(m_state.group));
        break;
    case MessageType::EchoRequest:
        reply(h, from, port, MessageType::EchoResponse, packet.payload.left(64));
        break;
    case MessageType::LightGet:
    case MessageType::LightSetColor:
    case MessageType::LightSetWaveform:
        reply(h, from, port, MessageType::LightState,
              encodeLightState({ m_state.color, m_state.powered, m_state.label }));
        break;
    case MessageType::LightGetPower:
    case MessageType::LightSetPower:
        reply(h, from, port, MessageType::LightStatePower, encodePowerLevel(m_state.powered));
        break;
    case MessageType::Acknowledgement:
        break;
    default: {
        QByteArray unhandled(2, '\0');
        qToLittleEndian<quint16>(h.type, reinterpret_cast<uchar *>(unhandled.data()));
        reply(h, from, port, MessageType::StateUnhandled, unhandled);
        break;
    }
    }
}

} // namespace lumen::sim
