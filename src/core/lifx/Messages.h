#pragma once

#include <QByteArray>
#include <QString>

#include <optional>

namespace lumen::lifx {

// Message type ids from the LIFX LAN protocol.
enum class MessageType : quint16 {
    GetService = 2,
    StateService = 3,
    GetHostFirmware = 14,
    StateHostFirmware = 15,
    GetWifiInfo = 16,
    StateWifiInfo = 17,
    GetPower = 20,
    SetPower = 21,
    StatePower = 22,
    GetLabel = 23,
    SetLabel = 24,
    StateLabel = 25,
    GetVersion = 32,
    StateVersion = 33,
    GetInfo = 34,
    StateInfo = 35,
    SetReboot = 38,
    Acknowledgement = 45,
    GetLocation = 48,
    SetLocation = 49,
    StateLocation = 50,
    GetGroup = 51,
    SetGroup = 52,
    StateGroup = 53,
    EchoRequest = 58,
    EchoResponse = 59,
    LightGet = 101,
    LightSetColor = 102,
    LightSetWaveform = 103,
    LightState = 107,
    LightGetPower = 116,
    LightSetPower = 117,
    LightStatePower = 118,
    SetAccessPoint = 305,   // setup mode only: join a Wi-Fi network (not in the official docs)
    StateUnhandled = 223,
};

constexpr quint16 operator+(MessageType t) { return static_cast<quint16>(t); }

// Human-readable name for logs, e.g. "LightState (107)".
QString messageName(quint16 type);

// The State message a device answers `request` with, or 0 when we don't know it.
quint16 expectedReply(quint16 request);

// Hue, saturation, brightness: 0-65535. Kelvin: 1500-9000 depending on product.
struct Hsbk
{
    quint16 hue = 0;
    quint16 saturation = 0;
    quint16 brightness = 0;
    quint16 kelvin = 3500;

    bool operator==(const Hsbk &) const = default;
};

struct LightState
{
    Hsbk color;
    bool powered = false;
    QString label;
};

struct StateService
{
    quint8 service = 0;   // 1 = UDP
    quint32 port = 0;
};

struct HostFirmware
{
    quint64 build = 0;    // nanoseconds since epoch
    quint16 major = 0;
    quint16 minor = 0;
};

struct Info
{
    quint64 time = 0;       // device clock, ns since epoch
    quint64 uptime = 0;     // ns
    quint64 downtime = 0;   // ns, last power off period (approximate)
};

// Waveforms for LightSetWaveform.
enum class Waveform : quint8 { Saw = 0, Sine = 1, HalfSine = 2, Triangle = 3, Pulse = 4 };

struct WaveformRequest
{
    bool transient = true;   // return to the original colour afterwards
    Hsbk color;
    quint32 periodMs = 600;
    float cycles = 3;
    qint16 skewRatio = 0;    // Pulse duty cycle: -32768 (0%) … 32767 (100%); 0 is 50%
    Waveform waveform = Waveform::Pulse;
};

// Wi-Fi security for SetAccessPoint, as numbered by the LIFX firmware (community-documented).
enum class WifiSecurity : quint8 { Open = 1, WepPsk = 2, WpaTkipPsk = 3, WpaAesPsk = 4, Wpa2AesPsk = 5, Wpa2TkipPsk = 6, Wpa2MixedPsk = 7 };

struct AccessPoint
{
    QString ssid;            // up to 32 bytes UTF-8
    QString password;        // up to 64 bytes UTF-8
    WifiSecurity security = WifiSecurity::Wpa2AesPsk;
};

struct Version
{
    quint32 vendor = 0;
    quint32 product = 0;
};

// Shared shape of StateGroup and StateLocation (and their Set messages).
struct Membership
{
    QByteArray id;        // 16-byte UUID
    QString label;
    quint64 updatedAt = 0;
};

// Payload encoders.
QByteArray encodeSetColor(const Hsbk &color, quint32 durationMs);
QByteArray encodeLightSetPower(bool on, quint32 durationMs);
QByteArray encodeLabel(const QString &label);              // SetLabel / StateLabel
QByteArray encodeMembership(const Membership &m);          // Set/StateGroup, Set/StateLocation
QByteArray encodeLightState(const LightState &s);
QByteArray encodeStateService(const StateService &s);
QByteArray encodeHostFirmware(const HostFirmware &f);
QByteArray encodeWifiInfo(float signalMilliwatts);
QByteArray encodeVersion(const Version &v);
QByteArray encodePowerLevel(bool on);                      // StatePower / LightStatePower
QByteArray encodeInfo(const Info &i);
QByteArray encodeSetWaveform(const WaveformRequest &w);
QByteArray encodeSetAccessPoint(const AccessPoint &ap);   // empty if the SSID or password is too long

// Payload decoders. nullopt when the payload is too short.
std::optional<LightState> decodeLightState(const QByteArray &payload);
std::optional<StateService> decodeStateService(const QByteArray &payload);
std::optional<QString> decodeLabel(const QByteArray &payload);
std::optional<Membership> decodeMembership(const QByteArray &payload);
std::optional<HostFirmware> decodeHostFirmware(const QByteArray &payload);
std::optional<int> decodeWifiRssi(const QByteArray &payload);   // dBm
std::optional<Version> decodeVersion(const QByteArray &payload);
std::optional<Info> decodeInfo(const QByteArray &payload);
std::optional<WaveformRequest> decodeSetWaveform(const QByteArray &payload);
std::optional<AccessPoint> decodeSetAccessPoint(const QByteArray &payload);
std::optional<bool> decodePowerLevel(const QByteArray &payload);
std::optional<Hsbk> decodeSetColor(const QByteArray &payload);
std::optional<bool> decodeLightSetPower(const QByteArray &payload);

} // namespace lumen::lifx
