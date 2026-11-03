#pragma once

#include "Qos.h"
#include "lifx/LanClient.h"
#include "lifx/Messages.h"
#include "lifx/Products.h"

#include <QDateTime>
#include <QObject>

#include <array>
#include <optional>

namespace lumen {

// Everything Lumen knows about one LIFX device, as QML-readable properties.
// Only DeviceManager writes to it.
class Device : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString serial READ serialString CONSTANT)
    Q_PROPERTY(QString address READ address NOTIFY changed)
    Q_PROPERTY(QString label READ label NOTIFY changed)
    Q_PROPERTY(bool online READ online NOTIFY changed)
    // Known from an earlier run and not heard from since Lumen started: most likely switched off at
    // the wall. Shown with what it last reported. Cleared for good once it answers.
    Q_PROPERTY(bool remembered READ remembered NOTIFY changed)
    Q_PROPERTY(bool powered READ powered NOTIFY changed)         // as last reported by the device
    Q_PROPERTY(bool powerPending READ powerPending NOTIFY changed)
    Q_PROPERTY(bool targetPowered READ targetPowered NOTIFY changed) // requested while pending, else reported
    Q_PROPERTY(QString lastFailure READ lastFailure NOTIFY changed)  // the last Reliable request it never confirmed
    Q_PROPERTY(double hue READ hue NOTIFY changed)               // degrees, 0-360
    Q_PROPERTY(double saturation READ saturation NOTIFY changed) // 0-1
    Q_PROPERTY(double brightness READ brightness NOTIFY changed) // 0-1
    Q_PROPERTY(int kelvin READ kelvin NOTIFY changed)
    Q_PROPERTY(QString color READ color NOTIFY changed)          // display colour, "#rrggbb"
    // Colour as requested while a colour request is pending, else as reported. For controls.
    Q_PROPERTY(bool colorPending READ colorPending NOTIFY changed)
    Q_PROPERTY(double targetHue READ targetHue NOTIFY changed)
    Q_PROPERTY(double targetSaturation READ targetSaturation NOTIFY changed)
    Q_PROPERTY(double targetBrightness READ targetBrightness NOTIFY changed)
    Q_PROPERTY(int targetKelvin READ targetKelvin NOTIFY changed)
    Q_PROPERTY(QString productName READ productName NOTIFY changed)
    Q_PROPERTY(int productId READ productId NOTIFY changed)
    Q_PROPERTY(bool supportsColor READ supportsColor NOTIFY changed)
    Q_PROPERTY(int kelvinMin READ kelvinMin NOTIFY changed)
    Q_PROPERTY(int kelvinMax READ kelvinMax NOTIFY changed)
    Q_PROPERTY(QString firmware READ firmware NOTIFY changed)
    // Behind the newest firmware seen on another device of the same product in this home.
    Q_PROPERTY(bool firmwareBehind READ firmwareBehind NOTIFY changed)
    Q_PROPERTY(QString newestFirmware READ newestFirmware NOTIFY changed)
    Q_PROPERTY(int port READ port NOTIFY changed)
    Q_PROPERTY(QString group READ group NOTIFY changed)
    Q_PROPERTY(QString groupId READ groupId NOTIFY changed)
    Q_PROPERTY(QString location READ location NOTIFY changed)
    Q_PROPERTY(QString locationId READ locationId NOTIFY changed)
    Q_PROPERTY(int rssi READ rssi NOTIFY changed)                // dBm, 0 until known
    Q_PROPERTY(QDateTime lastSeen READ lastSeen NOTIFY changed)
    Q_PROPERTY(QDateTime firmwareBuild READ firmwareBuild NOTIFY changed)
    // Uptime as reported, and when: add the time since `uptimeSampledAt` for a live figure.
    Q_PROPERTY(qint64 uptimeMs READ uptimeMs NOTIFY changed)
    Q_PROPERTY(QDateTime uptimeSampledAt READ uptimeSampledAt NOTIFY changed)
    Q_PROPERTY(bool groupPending READ groupPending NOTIFY changed)
    // Regular polls since Lumen started: answered, and unanswered even after retries.
    Q_PROPERTY(int pollsAnswered READ pollsAnswered NOTIFY changed)
    Q_PROPERTY(int pollsMissed READ pollsMissed NOTIFY changed)

public:
    // roomKey() for a device that reports no group: new, reset, or never put in a room.
    static inline const QString kNoRoom = QStringLiteral("none");

    // What a control request can change; each has its own keep-last delivery.
    enum class Attribute { Power, Color, Label, Group, Count };

    Device(const lifx::Serial &serial, const lifx::Endpoint &endpoint, QObject *parent = nullptr);

    const lifx::Serial &serial() const { return m_serial; }
    QString serialString() const { return lifx::serialToString(m_serial); }
    const lifx::Endpoint &endpoint() const { return m_endpoint; }
    QString address() const { return m_endpoint.address.toString(); }
    int port() const { return m_endpoint.port; }

    QString label() const { return m_label; }
    bool online() const { return m_online; }
    bool remembered() const { return m_remembered; }
    bool powered() const { return m_powered; }
    bool powerPending() const { return m_desiredPower.has_value(); }
    bool targetPowered() const { return m_desiredPower.value_or(m_powered); }
    const lifx::Hsbk &hsbk() const { return m_color; }
    double hue() const { return m_color.hue / 65535.0 * 360.0; }
    double saturation() const { return m_color.saturation / 65535.0; }
    double brightness() const { return m_color.brightness / 65535.0; }
    int kelvin() const { return m_color.kelvin; }
    QString color() const;
    bool colorPending() const { return m_desiredColor.has_value(); }
    const lifx::Hsbk &targetHsbk() const { return m_desiredColor ? *m_desiredColor : m_color; }
    double targetHue() const { return targetHsbk().hue / 65535.0 * 360.0; }
    double targetSaturation() const { return targetHsbk().saturation / 65535.0; }
    double targetBrightness() const { return targetHsbk().brightness / 65535.0; }
    int targetKelvin() const { return targetHsbk().kelvin; }
    const lifx::Product &product() const { return m_product; }
    QString productName() const { return m_product.name; }
    int productId() const { return static_cast<int>(m_product.pid); }
    bool supportsColor() const { return m_product.color; }
    int kelvinMin() const { return m_product.kelvinMin; }
    int kelvinMax() const { return m_product.kelvinMax; }
    QString firmware() const { return m_firmware; }
    bool firmwareBehind() const { return !m_newestFirmware.isEmpty() && m_newestFirmware != m_firmware; }
    QString newestFirmware() const { return m_newestFirmware; }
    QString group() const { return m_group.label; }
    QString groupId() const { return QString::fromLatin1(m_group.id.toHex()); }
    // The room this device belongs in: its group id, kNoRoom if it has none, empty until known.
    QString roomKey() const
    {
        if (!m_groupKnown)
            return {};
        const bool none = m_group.label.isEmpty() || m_group.id.count('\0') == m_group.id.size();
        return none ? kNoRoom : groupId();
    }
    QString location() const { return m_location.label; }
    QString locationId() const { return QString::fromLatin1(m_location.id.toHex()); }
    int rssi() const { return m_rssi; }
    QDateTime lastSeen() const { return m_lastSeen; }
    QString lastFailure() const { return m_lastFailure; }
    QDateTime firmwareBuild() const { return m_firmwareBuild; }
    qint64 uptimeMs() const { return m_uptimeMs; }
    QDateTime uptimeSampledAt() const { return m_uptimeSampledAt; }
    bool groupPending() const { return m_desiredGroup.has_value(); }
    int pollsAnswered() const { return m_pollsAnswered; }
    int pollsMissed() const { return m_pollsMissed; }

signals:
    void changed();

private:
    friend class DeviceManager;

    lifx::Serial m_serial;
    lifx::Endpoint m_endpoint;
    QString m_label;
    bool m_online = true;
    bool m_remembered = false;
    bool m_powered = false;
    lifx::Hsbk m_color;
    lifx::Product m_product;
    QString m_firmware;
    quint32 m_firmwareVersion = 0;   // major << 16 | minor, for comparing
    QString m_newestFirmware;        // set by DeviceManager when another device of this product is newer
    lifx::Membership m_group;
    bool m_groupKnown = false;
    lifx::Membership m_location;
    int m_rssi = 0;
    QDateTime m_lastSeen;
    QDateTime m_firmwareBuild;
    qint64 m_uptimeMs = -1;
    QDateTime m_uptimeSampledAt;

    // Requested values the device hasn't confirmed yet. Cleared when State matches, or when a
    // Reliable request runs out of time; never by sending the request.
    std::optional<bool> m_desiredPower;
    std::optional<lifx::Hsbk> m_desiredColor;
    std::optional<QString> m_desiredLabel;
    std::optional<lifx::Membership> m_desiredGroup;
    QString m_lastFailure;

    // Delivery bookkeeping for each attribute, owned by DeviceManager.
    struct Write
    {
        int id = 0;              // newest request; older delivery loops see a different id and stop
        Qos qos;
        qint64 deadline = 0;
        int durationMs = 0;
    };
    std::array<Write, int(Attribute::Count)> m_writes;

    // Polling bookkeeping, owned by DeviceManager.
    qint64 m_lastPolled = 0;
    qint64 m_lastWifiPoll = 0;
    int m_missedPolls = 0;
    int m_pollsAnswered = 0;
    int m_pollsMissed = 0;
};

// Sort order for labels and room names: case-insensitive, and "Light 2" before "Light 10".
int compareNames(const QString &a, const QString &b);

} // namespace lumen
