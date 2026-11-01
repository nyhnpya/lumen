#pragma once

#include <QByteArray>
#include <QString>

#include <array>
#include <optional>

namespace lumen::lifx {

// A device serial is its MAC address; LIFX puts it in the first 6 bytes of the 8-byte target field.
using Serial = std::array<quint8, 6>;

QString serialToString(const Serial &serial);
std::optional<Serial> serialFromString(const QString &text);

constexpr quint16 kProtocol = 1024;
constexpr int kHeaderSize = 36;
constexpr quint16 kDefaultPort = 56700;

// The 36-byte LIFX LAN header: frame header, frame address, protocol header.
struct Header
{
    quint16 size = kHeaderSize;     // whole message, header included
    bool tagged = false;            // true when addressed to all devices (target all zero)
    quint32 source = 0;             // our client id; devices echo it in replies
    Serial target{};                // all zero for broadcast
    bool ackRequired = false;
    bool resRequired = false;
    quint8 sequence = 0;
    quint16 type = 0;
};

struct Packet
{
    Header header;
    QByteArray payload;
};

// Builds a complete message. size and tagged are derived from the payload and target.
QByteArray encode(Header header, const QByteArray &payload = {});

// Returns nullopt for anything that isn't a well-formed LIFX message.
std::optional<Packet> decode(const QByteArray &datagram);

} // namespace lumen::lifx
