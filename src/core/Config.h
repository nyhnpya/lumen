#pragma once

#include <QObject>
#include <QVariantList>

#include <array>

namespace lumen {

// Every tunable timing and reliability value, described once (label, unit, range, default, help)
// so the Settings screen can be generated from the table. Persistent instances save to QSettings
// and every change applies immediately through `changed`.
class Config : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList fields READ fields CONSTANT)
    Q_PROPERTY(int revision READ revision NOTIFY changed)   // bumps on every change; bind to it in QML

public:
    enum Key {
        // Polling
        PollIntervalMs,
        WifiPollIntervalMs,
        OfflineAfterMisses,
        DiscoveryIntervalMs,
        // Finding lights
        SweepHostsPerSecond,
        SweepMaxHosts,
        WifiScanIntervalMs,
        GatewayRefreshMs,
        GatewayTimeoutMs,
        // LIFX Cloud
        CloudRefreshMs,
        CloudTimeoutMs,
        // Setting lights up
        SetupFindTimeoutMs,
        SetupLeaveTimeoutMs,
        SetupReturnTimeoutMs,
        SetupJoinTimeoutMs,
        // Delivery
        ReliableDeadlineMs,
        ReplyTimeoutMs,
        ReadRetries,
        SetAckRetries,
        MinMessageGapMs,
        // Transitions
        FadeMs,
        PreviewFadeMs,
        PreviewThrottleMs,
        // Confirmation
        ColorTolerancePermille,
        KelvinTolerance,
        // Workbench
        PacketLogLimit,
        IdentifyCycles,
        IdentifyPeriodMs,
        // Audit
        AuditWeakSignalDbm,
        AuditVeryWeakSignalDbm,
        AuditMissedPollsPercent,
        AuditMinPolls,
        AuditRestartedMinutes,
        // Screen
        ReturnHomeAfterS,
        ScreenSaverAfterS,
        // Climate
        ThermostatConfirmS,
        // Hub
        HubDiscoveryHeartbeatMs,
        HubLeaseS,
        HubSlowS,
        KeyCount
    };
    Q_ENUM(Key)

    struct Field
    {
        const char *key;        // QSettings key and QML name
        const char *group;
        const char *label;
        const char *unit;
        int min, max, step, defaultValue;
        const char *help;
    };

    // `persistent`: load from and save to QSettings. Tests use non-persistent instances.
    explicit Config(bool persistent = false, QObject *parent = nullptr);

    int value(Key key) const { return m_values[key]; }
    void setValue(Key key, int value);

    Q_INVOKABLE int value(const QString &key) const;
    Q_INVOKABLE void setValue(const QString &key, int value);
    Q_INVOKABLE void reset(const QString &key);
    Q_INVOKABLE void resetAll();

    static const Field &field(Key key);
    QVariantList fields() const;
    int revision() const { return m_revision; }

signals:
    void changed();

private:
    int indexOf(const QString &key) const;
    void store(Key key);

    bool m_persistent;
    std::array<int, KeyCount> m_values{};
    int m_revision = 0;
};

} // namespace lumen
