#pragma once

#include "Device.h"

#include <QAbstractListModel>

namespace lumen {

class DeviceManager;

// One LIFX group, with live totals for its devices. Owned by RoomListModel.
class Room : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString groupId READ groupId CONSTANT)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(bool assigned READ assigned CONSTANT)   // false for the devices that aren't in any room
    Q_PROPERTY(QList<QObject *> devices READ deviceObjects NOTIFY membersChanged)   // sorted by label
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int onCount READ onCount NOTIFY changed)            // online and reported on
    Q_PROPERTY(int offlineCount READ offlineCount NOTIFY changed)
    // Of those, remembered from an earlier run (most likely without power), and the rest: lights
    // that stopped answering while Lumen was running.
    Q_PROPERTY(int rememberedCount READ rememberedCount NOTIFY changed)
    Q_PROPERTY(int notRespondingCount READ notRespondingCount NOTIFY changed)
    Q_PROPERTY(int pendingCount READ pendingCount NOTIFY changed)  // devices with a power request in flight
    Q_PROPERTY(bool anyTargetOn READ anyTargetOn NOTIFY changed)   // what "Toggle all" acts on
    Q_PROPERTY(double brightness READ brightness NOTIFY changed)   // mean target brightness of lit devices
    Q_PROPERTY(QStringList litColors READ litColors NOTIFY changed) // display colours, brightest first

public:
    Room(const QString &groupId, QObject *parent = nullptr);

    QString groupId() const { return m_groupId; }
    QString name() const;
    bool assigned() const { return m_groupId != Device::kNoRoom; }
    const QList<Device *> &devices() const { return m_devices; }
    QList<QObject *> deviceObjects() const { return { m_devices.begin(), m_devices.end() }; }
    int count() const { return m_devices.size(); }
    int onCount() const;
    int offlineCount() const;
    int rememberedCount() const;
    int notRespondingCount() const { return offlineCount() - rememberedCount(); }
    int pendingCount() const;
    bool anyTargetOn() const;
    double brightness() const;
    QStringList litColors() const;

signals:
    void changed();          // any device's state
    void membersChanged();   // devices joined, left or re-ordered

private:
    friend class RoomListModel;
    bool sortDevices();      // true if the order changed

    QString m_groupId;
    QList<Device *> m_devices;
};

// Rooms (LIFX groups) sorted by name, plus whole-home totals. Devices appear once their group is
// known, and move between rooms when they are regrouped. Devices with no group share a "Not in a
// room" entry, sorted last.
class RoomListModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int deviceCount READ deviceCount NOTIFY totalsChanged)
    Q_PROPERTY(int onCount READ onCount NOTIFY totalsChanged)
    Q_PROPERTY(int offlineCount READ offlineCount NOTIFY totalsChanged)
    Q_PROPERTY(int rememberedCount READ rememberedCount NOTIFY totalsChanged)
    Q_PROPERTY(int notRespondingCount READ notRespondingCount NOTIFY totalsChanged)
    Q_PROPERTY(int litRoomCount READ litRoomCount NOTIFY totalsChanged)
    Q_PROPERTY(QStringList litColors READ litColors NOTIFY totalsChanged)   // whole home, brightest first

public:
    enum Role { RoomRole = Qt::UserRole + 1, NameRole };

    explicit RoomListModel(DeviceManager *manager, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_rooms.size(); }
    Room *room(int row) const { return m_rooms.value(row); }
    Room *find(const QString &groupId) const;
    int deviceCount() const;
    int onCount() const;
    int offlineCount() const;
    int rememberedCount() const;
    int notRespondingCount() const { return offlineCount() - rememberedCount(); }
    int litRoomCount() const;
    QStringList litColors() const;
    // Named rooms as { groupId, name }, for pickers.
    Q_INVOKABLE QVariantList choices() const;
    // Every room in display order, for layouts that need them as a list.
    Q_INVOKABLE QList<QObject *> all() const { return { m_rooms.begin(), m_rooms.end() }; }

signals:
    void countChanged();
    void totalsChanged();

private:
    void track(Device *device);
    void untrack(Device *device);
    void leaveRoom(Device *device);
    void place(Device *device);
    int insertPosition(const Room *room) const;
    void resortRoom(Room *room);

    QList<Room *> m_rooms;
    QHash<Device *, Room *> m_roomOf;
    QList<Device *> m_devices;
};

} // namespace lumen
