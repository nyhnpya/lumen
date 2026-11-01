#include "Messages.h"

#include <QHash>
#include <QtEndian>

#include <cmath>
#include <cstring>

namespace lumen::lifx {

namespace {

constexpr int kLabelSize = 32;
constexpr int kUuidSize = 16;

uchar *bytes(QByteArray &a) { return reinterpret_cast<uchar *>(a.data()); }
const uchar *bytes(const QByteArray &a) { return reinterpret_cast<const uchar *>(a.constData()); }

void putHsbk(uchar *p, const Hsbk &c)
{
    qToLittleEndian<quint16>(c.hue, p);
    qToLittleEndian<quint16>(c.saturation, p + 2);
    qToLittleEndian<quint16>(c.brightness, p + 4);
    qToLittleEndian<quint16>(c.kelvin, p + 6);
}

Hsbk getHsbk(const uchar *p)
{
    return { qFromLittleEndian<quint16>(p), qFromLittleEndian<quint16>(p + 2),
             qFromLittleEndian<quint16>(p + 4), qFromLittleEndian<quint16>(p + 6) };
}

// Labels are fixed 32-byte UTF-8 fields, NUL padded (not necessarily NUL terminated).
QString getLabel(const char *p)
{
    return QString::fromUtf8(p, qstrnlen(p, kLabelSize));
}

void putLabel(char *p, const QString &label)
{
    QByteArray utf8 = label.toUtf8().left(kLabelSize);
    std::memcpy(p, utf8.constData(), utf8.size());
}

} // namespace

QString messageName(quint16 type)
{
    static const QHash<quint16, QString> names = {
        { 2, "GetService" }, { 3, "StateService" }, { 14, "GetHostFirmware" }, { 15, "StateHostFirmware" },
        { 16, "GetWifiInfo" }, { 17, "StateWifiInfo" }, { 20, "GetPower" }, { 21, "SetPower" },
        { 22, "StatePower" }, { 23, "GetLabel" }, { 24, "SetLabel" }, { 25, "StateLabel" },
        { 32, "GetVersion" }, { 33, "StateVersion" }, { 34, "GetInfo" }, { 35, "StateInfo" },
        { 38, "SetReboot" }, { 45, "Acknowledgement" }, { 48, "GetLocation" },
        { 49, "SetLocation" }, { 50, "StateLocation" }, { 51, "GetGroup" }, { 52, "SetGroup" },
        { 53, "StateGroup" }, { 58, "EchoRequest" }, { 59, "EchoResponse" }, { 101, "LightGet" },
        { 102, "LightSetColor" }, { 103, "LightSetWaveform" }, { 107, "LightState" },
        { 116, "LightGetPower" }, { 117, "LightSetPower" }, { 118, "LightStatePower" }, { 305, "SetAccessPoint" },
        { 223, "StateUnhandled" },
    };
    return QStringLiteral("%1 (%2)").arg(names.value(type, QStringLiteral("Unknown")), QString::number(type));
}

quint16 expectedReply(quint16 request)
{
    using T = MessageType;
    switch (static_cast<T>(request)) {
    case T::GetService: return +T::StateService;
    case T::GetHostFirmware: return +T::StateHostFirmware;
    case T::GetWifiInfo: return +T::StateWifiInfo;
    case T::GetPower: case T::SetPower: return +T::StatePower;
    case T::GetLabel: case T::SetLabel: return +T::StateLabel;
    case T::GetVersion: return +T::StateVersion;
    case T::GetInfo: return +T::StateInfo;
    case T::GetLocation: case T::SetLocation: return +T::StateLocation;
    case T::GetGroup: case T::SetGroup: return +T::StateGroup;
    case T::EchoRequest: return +T::EchoResponse;
    case T::LightGet: case T::LightSetColor: case T::LightSetWaveform: return +T::LightState;
    case T::LightGetPower: case T::LightSetPower: return +T::LightStatePower;
    default: return 0;
    }
}

QByteArray encodeSetColor(const Hsbk &color, quint32 durationMs)
{
    QByteArray out(13, '\0');
    putHsbk(bytes(out) + 1, color);   // byte 0 is reserved
    qToLittleEndian<quint32>(durationMs, bytes(out) + 9);
    return out;
}

QByteArray encodeLightSetPower(bool on, quint32 durationMs)
{
    QByteArray out(6, '\0');
    qToLittleEndian<quint16>(on ? 65535 : 0, bytes(out));
    qToLittleEndian<quint32>(durationMs, bytes(out) + 2);
    return out;
}

QByteArray encodeLabel(const QString &label)
{
    QByteArray out(kLabelSize, '\0');
    putLabel(out.data(), label);
    return out;
}

QByteArray encodeMembership(const Membership &m)
{
    QByteArray out(kUuidSize + kLabelSize + 8, '\0');
    std::memcpy(out.data(), m.id.constData(), qMin<qsizetype>(m.id.size(), kUuidSize));
    putLabel(out.data() + kUuidSize, m.label);
    qToLittleEndian<quint64>(m.updatedAt, bytes(out) + kUuidSize + kLabelSize);
    return out;
}

QByteArray encodeLightState(const LightState &s)
{
    QByteArray out(52, '\0');
    putHsbk(bytes(out), s.color);
    qToLittleEndian<quint16>(s.powered ? 65535 : 0, bytes(out) + 10);
    putLabel(out.data() + 12, s.label);
    return out;
}

QByteArray encodeStateService(const StateService &s)
{
    QByteArray out(5, '\0');
    bytes(out)[0] = s.service;
    qToLittleEndian<quint32>(s.port, bytes(out) + 1);
    return out;
}

QByteArray encodeInfo(const Info &i)
{
    QByteArray out(24, '\0');
    qToLittleEndian<quint64>(i.time, bytes(out));
    qToLittleEndian<quint64>(i.uptime, bytes(out) + 8);
    qToLittleEndian<quint64>(i.downtime, bytes(out) + 16);
    return out;
}

QByteArray encodeSetWaveform(const WaveformRequest &w)
{
    QByteArray out(21, '\0');
    bytes(out)[1] = w.transient ? 1 : 0;   // byte 0 is reserved
    putHsbk(bytes(out) + 2, w.color);
    qToLittleEndian<quint32>(w.periodMs, bytes(out) + 10);
    qToLittleEndian<float>(w.cycles, bytes(out) + 14);
    qToLittleEndian<qint16>(w.skewRatio, bytes(out) + 18);
    bytes(out)[20] = static_cast<uchar>(w.waveform);
    return out;
}

// interface (2 = station), SSID[32], password[64], security: 98 bytes.
QByteArray encodeSetAccessPoint(const AccessPoint &ap)
{
    const QByteArray ssid = ap.ssid.toUtf8(), password = ap.password.toUtf8();
    if (ssid.isEmpty() || ssid.size() > 32 || password.size() > 64)
        return {};
    QByteArray out(98, '\0');
    bytes(out)[0] = 2;
    std::memcpy(out.data() + 1, ssid.constData(), ssid.size());
    std::memcpy(out.data() + 33, password.constData(), password.size());
    bytes(out)[97] = static_cast<uchar>(ap.security);
    return out;
}

std::optional<AccessPoint> decodeSetAccessPoint(const QByteArray &payload)
{
    if (payload.size() < 98)
        return std::nullopt;
    const char *p = payload.constData();
    return AccessPoint{ QString::fromUtf8(p + 1, qstrnlen(p + 1, 32)), QString::fromUtf8(p + 33, qstrnlen(p + 33, 64)),
                        static_cast<WifiSecurity>(bytes(payload)[97]) };
}

QByteArray encodeHostFirmware(const HostFirmware &f)
{
    QByteArray out(20, '\0');
    qToLittleEndian<quint64>(f.build, bytes(out));
    qToLittleEndian<quint16>(f.minor, bytes(out) + 16);
    qToLittleEndian<quint16>(f.major, bytes(out) + 18);
    return out;
}

QByteArray encodeWifiInfo(float signalMilliwatts)
{
    QByteArray out(14, '\0');
    std::memcpy(out.data(), &signalMilliwatts, sizeof(float));   // little-endian on every target we ship
    return out;
}

QByteArray encodeVersion(const Version &v)
{
    QByteArray out(12, '\0');
    qToLittleEndian<quint32>(v.vendor, bytes(out));
    qToLittleEndian<quint32>(v.product, bytes(out) + 4);
    return out;
}

QByteArray encodePowerLevel(bool on)
{
    QByteArray out(2, '\0');
    qToLittleEndian<quint16>(on ? 65535 : 0, bytes(out));
    return out;
}

std::optional<LightState> decodeLightState(const QByteArray &payload)
{
    if (payload.size() < 52)
        return std::nullopt;
    LightState s;
    s.color = getHsbk(bytes(payload));
    s.powered = qFromLittleEndian<quint16>(bytes(payload) + 10) != 0;
    s.label = getLabel(payload.constData() + 12);
    return s;
}

std::optional<StateService> decodeStateService(const QByteArray &payload)
{
    if (payload.size() < 5)
        return std::nullopt;
    return StateService{ bytes(payload)[0], qFromLittleEndian<quint32>(bytes(payload) + 1) };
}

std::optional<QString> decodeLabel(const QByteArray &payload)
{
    if (payload.size() < kLabelSize)
        return std::nullopt;
    return getLabel(payload.constData());
}

std::optional<Membership> decodeMembership(const QByteArray &payload)
{
    if (payload.size() < kUuidSize + kLabelSize + 8)
        return std::nullopt;
    return Membership{ payload.left(kUuidSize), getLabel(payload.constData() + kUuidSize),
                       qFromLittleEndian<quint64>(bytes(payload) + kUuidSize + kLabelSize) };
}

std::optional<Info> decodeInfo(const QByteArray &payload)
{
    if (payload.size() < 24)
        return std::nullopt;
    return Info{ qFromLittleEndian<quint64>(bytes(payload)), qFromLittleEndian<quint64>(bytes(payload) + 8),
                 qFromLittleEndian<quint64>(bytes(payload) + 16) };
}

std::optional<WaveformRequest> decodeSetWaveform(const QByteArray &payload)
{
    if (payload.size() < 21)
        return std::nullopt;
    WaveformRequest w;
    w.transient = bytes(payload)[1] != 0;
    w.color = getHsbk(bytes(payload) + 2);
    w.periodMs = qFromLittleEndian<quint32>(bytes(payload) + 10);
    w.cycles = qFromLittleEndian<float>(bytes(payload) + 14);
    w.skewRatio = qFromLittleEndian<qint16>(bytes(payload) + 18);
    w.waveform = static_cast<Waveform>(bytes(payload)[20]);
    return w;
}

std::optional<HostFirmware> decodeHostFirmware(const QByteArray &payload)
{
    if (payload.size() < 20)
        return std::nullopt;
    return HostFirmware{ qFromLittleEndian<quint64>(bytes(payload)),
                         qFromLittleEndian<quint16>(bytes(payload) + 18),
                         qFromLittleEndian<quint16>(bytes(payload) + 16) };
}

std::optional<int> decodeWifiRssi(const QByteArray &payload)
{
    if (payload.size() < 4)
        return std::nullopt;
    float signal = 0;
    std::memcpy(&signal, payload.constData(), sizeof(float));
    if (signal <= 0)
        return std::nullopt;
    // Conversion from the LIFX docs: signal is in milliwatts.
    return static_cast<int>(std::floor(10 * std::log10(signal) + 0.5));
}

std::optional<Version> decodeVersion(const QByteArray &payload)
{
    if (payload.size() < 8)
        return std::nullopt;
    return Version{ qFromLittleEndian<quint32>(bytes(payload)), qFromLittleEndian<quint32>(bytes(payload) + 4) };
}

std::optional<bool> decodePowerLevel(const QByteArray &payload)
{
    if (payload.size() < 2)
        return std::nullopt;
    return qFromLittleEndian<quint16>(bytes(payload)) != 0;
}

std::optional<Hsbk> decodeSetColor(const QByteArray &payload)
{
    if (payload.size() < 13)
        return std::nullopt;
    return getHsbk(bytes(payload) + 1);
}

std::optional<bool> decodeLightSetPower(const QByteArray &payload)
{
    return decodePowerLevel(payload);
}

} // namespace lumen::lifx
