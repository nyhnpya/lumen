#include "Packet.h"

#include <QStringList>
#include <QtEndian>

#include <algorithm>

namespace lumen::lifx {

namespace {

// Bit layout of the 16-bit word after `size` in the frame header.
constexpr quint16 kProtocolMask = 0x0FFF;
constexpr quint16 kAddressable = 1 << 12;
constexpr quint16 kTagged = 1 << 13;

// Bit layout of the flags byte in the frame address.
constexpr quint8 kResRequired = 1 << 0;
constexpr quint8 kAckRequired = 1 << 1;

// Byte offsets within the header.
constexpr int kOffSize = 0;
constexpr int kOffProtocol = 2;
constexpr int kOffSource = 4;
constexpr int kOffTarget = 8;
constexpr int kOffFlags = 22;
constexpr int kOffSequence = 23;
constexpr int kOffType = 32;

} // namespace

QString serialToString(const Serial &serial)
{
    QStringList parts;
    for (quint8 b : serial)
        parts << QStringLiteral("%1").arg(b, 2, 16, QLatin1Char('0'));
    return parts.join(QLatin1Char(':'));
}

std::optional<Serial> serialFromString(const QString &text)
{
    QString hex = text;
    hex.remove(QLatin1Char(':')).remove(QLatin1Char('-'));
    if (hex.size() != 12)
        return std::nullopt;
    Serial serial{};
    for (int i = 0; i < 6; ++i) {
        bool ok = false;
        serial[i] = static_cast<quint8>(hex.mid(i * 2, 2).toUInt(&ok, 16));
        if (!ok)
            return std::nullopt;
    }
    return serial;
}

QByteArray encode(Header header, const QByteArray &payload)
{
    header.size = static_cast<quint16>(kHeaderSize + payload.size());
    header.tagged = std::all_of(header.target.begin(), header.target.end(), [](quint8 b) { return b == 0; });

    QByteArray out(kHeaderSize, '\0');
    auto *p = reinterpret_cast<uchar *>(out.data());

    quint16 protocolWord = kProtocol | kAddressable;
    if (header.tagged)
        protocolWord |= kTagged;

    qToLittleEndian<quint16>(header.size, p + kOffSize);
    qToLittleEndian<quint16>(protocolWord, p + kOffProtocol);
    qToLittleEndian<quint32>(header.source, p + kOffSource);
    std::copy(header.target.begin(), header.target.end(), p + kOffTarget);
    p[kOffFlags] = (header.resRequired ? kResRequired : 0) | (header.ackRequired ? kAckRequired : 0);
    p[kOffSequence] = header.sequence;
    qToLittleEndian<quint16>(header.type, p + kOffType);

    out.append(payload);
    return out;
}

std::optional<Packet> decode(const QByteArray &datagram)
{
    if (datagram.size() < kHeaderSize)
        return std::nullopt;

    const auto *p = reinterpret_cast<const uchar *>(datagram.constData());
    const quint16 size = qFromLittleEndian<quint16>(p + kOffSize);
    const quint16 protocolWord = qFromLittleEndian<quint16>(p + kOffProtocol);

    if (size != datagram.size() || (protocolWord & kProtocolMask) != kProtocol)
        return std::nullopt;

    Packet packet;
    Header &h = packet.header;
    h.size = size;
    h.tagged = protocolWord & kTagged;
    h.source = qFromLittleEndian<quint32>(p + kOffSource);
    std::copy(p + kOffTarget, p + kOffTarget + 6, h.target.begin());
    h.resRequired = p[kOffFlags] & kResRequired;
    h.ackRequired = p[kOffFlags] & kAckRequired;
    h.sequence = p[kOffSequence];
    h.type = qFromLittleEndian<quint16>(p + kOffType);
    packet.payload = datagram.mid(kHeaderSize);
    return packet;
}

} // namespace lumen::lifx
