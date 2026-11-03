#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>

#include <functional>

namespace lumen {

class Device;
class DeviceManager;

// Fleet health: checks every light for problems (not responding, not seen since Lumen started,
// weak Wi-Fi, unanswered polls, a recent restart, old firmware, setup gaps, LIFX Cloud trouble) and
// groups what it finds by kind, worst first. Recomputed shortly after anything changes. Thresholds come from Config.
class Audit : public QObject
{
    Q_OBJECT
    // { kind, severity ("critical" | "warning" | "info"), title, advice,
    //   lights: [{ device, serial, label, room, detail }] }, worst first.
    Q_PROPERTY(QVariantList issues READ issues NOTIFY changed)
    // Every light: { device, serial, label, room, severity ("" if fine), uptimeMs, missedPercent,
    //   cloud, findings: [title] }, worst first, then by name.
    Q_PROPERTY(QVariantList lights READ lights NOTIFY changed)
    Q_PROPERTY(int healthy READ healthy NOTIFY changed)     // no warning or critical finding
    Q_PROPERTY(int warnings READ warnings NOTIFY changed)   // lights whose worst finding is a warning
    Q_PROPERTY(int critical READ critical NOTIFY changed)
    Q_PROPERTY(int remembered READ remembered NOTIFY changed)   // not seen since Lumen started; not counted above
    Q_PROPERTY(bool cloudChecked READ cloudChecked NOTIFY changed)   // signed in and synced

public:
    enum class Severity { Info, Warning, Critical };
    struct Finding
    {
        QString kind;
        Severity severity;
        QString detail;   // about this light, e.g. "-84 dBm"
    };

    explicit Audit(DeviceManager *manager, QObject *parent = nullptr);

    // The LIFX Cloud's view of a light: "linked", "offline", "missing", or "" when not known.
    void setCloudStatus(std::function<QString(const QString &serial)> status) { m_cloudStatus = std::move(status); }
    // Whether Lumen holds a HomeKit/Matter setup code for a light.
    void setHasSetupCode(std::function<bool(const QString &serial)> has) { m_hasSetupCode = std::move(has); }

    QList<Finding> check(const Device *device) const;
    static QString title(const QString &kind, int count);

    QVariantList issues() const { return m_issues; }
    QVariantList lights() const { return m_lights; }
    int healthy() const { return m_healthy; }
    int warnings() const { return m_warnings; }
    int critical() const { return m_critical; }
    int remembered() const { return m_remembered; }
    bool cloudChecked() const { return m_cloudChecked; }

public slots:
    void scheduleUpdate();   // soon, once, however many changes arrive meanwhile
    void update();           // now

signals:
    void changed();

private:
    static bool isDefaultName(const QString &label);

    DeviceManager *m_manager;
    std::function<QString(const QString &)> m_cloudStatus;
    std::function<bool(const QString &)> m_hasSetupCode;
    QTimer m_pending;
    QTimer m_tick;   // time-based checks (a recent restart) change with nothing else changing

    QVariantList m_issues, m_lights;
    int m_healthy = 0, m_warnings = 0, m_critical = 0, m_remembered = 0;
    bool m_cloudChecked = false;
};

} // namespace lumen
