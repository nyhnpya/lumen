#pragma once

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QTimer>

namespace lumen {

class DeviceManager;

// Every light Lumen has found, kept in a JSON file so lights without power (switched off at the
// wall) still show in their rooms the next time Lumen starts. Each light's record is what it last
// reported; it's saved a moment after the light changes, and dropped when the light is forgotten.
class KnownDevices : public QObject
{
    Q_OBJECT

public:
    // Restores the devices in `file` into `manager`. An empty `file` keeps nothing (tests).
    KnownDevices(DeviceManager *manager, const QString &file, QObject *parent = nullptr);
    ~KnownDevices() override;

    int count() const { return m_records.size(); }
    void save();   // now, if anything changed

private:
    void load();
    void scheduleSave();

    DeviceManager *m_manager;
    QString m_file;
    QHash<QString, QJsonObject> m_records;   // by serial
    QTimer m_pending;
    bool m_dirty = false;
};

} // namespace lumen
