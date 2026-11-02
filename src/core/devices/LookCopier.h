#pragma once

#include "lifx/Messages.h"

#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>

namespace lumen {

class Device;
class DeviceManager;

// Copies one light's look (colour, brightness, white and power) onto other lights, one light at a
// time: each gets the look with Reliable delivery, and the next starts only once it has reported
// the look or failed to. From Home's drag and drop. Starting a new copy stops the one in progress.
class LookCopier : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY progressChanged)
    Q_PROPERTY(QString sourceName READ sourceName NOTIFY progressChanged)
    Q_PROPERTY(QString targetName READ targetName NOTIFY progressChanged)
    Q_PROPERTY(int total READ total NOTIFY progressChanged)
    Q_PROPERTY(int done READ done NOTIFY progressChanged)               // lights that reported the look
    Q_PROPERTY(QStringList failed READ failed NOTIFY progressChanged)   // labels of lights that didn't
    Q_PROPERTY(QString current READ current NOTIFY progressChanged)     // label of the light being set

public:
    explicit LookCopier(DeviceManager *manager, QObject *parent = nullptr);

    bool active() const { return m_index >= 0; }
    QString sourceName() const { return m_sourceName; }
    QString targetName() const { return m_targetName; }
    int total() const { return int(m_targets.size()); }
    int done() const { return m_done; }
    QStringList failed() const { return m_failed; }
    QString current() const;

    // The look comes from the brightest of `sources` that is on (or the first online one, if all
    // are off) and is captured now. Lights in `sources` aren't changed; offline ones count as failed.
    Q_INVOKABLE void start(const QStringList &sources, const QStringList &targets, const QString &sourceName,
                           const QString &targetName);
    // Stop after the light in progress; lights not yet reached are left as they are.
    Q_INVOKABLE void stop();

signals:
    void progressChanged();
    void finished(int done, int failed, bool stopped);

private:
    void next();
    void settled(Device *device, bool confirmed);
    void finishCurrent(bool ok);
    void end(bool stopped);

    DeviceManager *m_manager;
    QString m_sourceName, m_targetName;
    QStringList m_targets;
    lifx::Hsbk m_color;
    bool m_powered = false;

    int m_index = -1;          // the light being set; -1 when idle
    int m_outstanding = 0;     // its requests still to settle
    bool m_currentFailed = false;
    bool m_stopping = false;
    int m_done = 0;
    QStringList m_failed;
    QTimer m_guard;            // a request replaced by a newer one never settles
};

} // namespace lumen
