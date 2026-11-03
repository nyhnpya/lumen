#include "RoomListModel.h"
#include "DeviceManager.h"

#include <QVariantMap>

#include <algorithm>

namespace lumen {

namespace {

bool lit(const Device *d) { return d->online() && d->powered(); }

QStringList colorsBrightestFirst(QList<Device *> devices)
{
    devices.removeIf([](Device *d) { return !lit(d); });
    std::stable_sort(devices.begin(), devices.end(),
                     [](Device *a, Device *b) { return a->brightness() > b->brightness(); });
    QStringList colors;
    for (Device *d : devices)
        colors << d->color();
    return colors;
}

} // namespace

Room::Room(const QString &groupId, QObject *parent)
    : QObject(parent)
    , m_groupId(groupId)
{
}

QString Room::name() const
{
    if (!assigned())
        return tr("Not in a room");
    return m_devices.isEmpty() ? QString() : m_devices.first()->group();
}

int Room::onCount() const
{
    return std::count_if(m_devices.begin(), m_devices.end(), lit);
}

int Room::offlineCount() const
{
    return std::count_if(m_devices.begin(), m_devices.end(), [](Device *d) { return !d->online(); });
}

int Room::rememberedCount() const
{
    return std::count_if(m_devices.begin(), m_devices.end(), [](Device *d) { return d->remembered(); });
}

int Room::pendingCount() const
{
    return std::count_if(m_devices.begin(), m_devices.end(), [](Device *d) { return d->powerPending(); });
}

bool Room::anyTargetOn() const
{
    return std::any_of(m_devices.begin(), m_devices.end(), [](Device *d) { return d->online() && d->targetPowered(); });
}

double Room::brightness() const
{
    double sum = 0;
    int n = 0;
    for (Device *d : m_devices) {
        if (d->online() && d->targetPowered()) {
            sum += d->targetBrightness();
            ++n;
        }
    }
    return n ? sum / n : 1.0;
}

QStringList Room::litColors() const
{
    return colorsBrightestFirst(m_devices);
}

bool Room::sortDevices()
{
    const QList<Device *> before = m_devices;
    std::stable_sort(m_devices.begin(), m_devices.end(), [](Device *a, Device *b) {
        if (const int c = compareNames(a->label(), b->label()))
            return c < 0;
        return a->serialString() < b->serialString();
    });
    return m_devices != before;
}

RoomListModel::RoomListModel(DeviceManager *manager, QObject *parent)
    : QAbstractListModel(parent)
{
    for (Device *d : manager->devices())
        track(d);
    connect(manager, &DeviceManager::deviceAdded, this, &RoomListModel::track);
    connect(manager, &DeviceManager::deviceRemoved, this, &RoomListModel::untrack);
}

int RoomListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rooms.size();
}

QVariant RoomListModel::data(const QModelIndex &index, int role) const
{
    Room *room = m_rooms.value(index.row());
    if (!index.isValid() || !room)
        return {};
    switch (role) {
    case RoomRole: return QVariant::fromValue(room);
    case NameRole: return room->name();
    default: return {};
    }
}

QHash<int, QByteArray> RoomListModel::roleNames() const
{
    return { { RoomRole, "room" }, { NameRole, "name" } };
}

Room *RoomListModel::find(const QString &groupId) const
{
    for (Room *r : m_rooms) {
        if (r->groupId() == groupId)
            return r;
    }
    return nullptr;
}

int RoomListModel::deviceCount() const
{
    return m_devices.size();
}

int RoomListModel::onCount() const
{
    return std::count_if(m_devices.begin(), m_devices.end(), lit);
}

int RoomListModel::offlineCount() const
{
    return std::count_if(m_devices.begin(), m_devices.end(), [](Device *d) { return !d->online(); });
}

int RoomListModel::rememberedCount() const
{
    return std::count_if(m_devices.begin(), m_devices.end(), [](Device *d) { return d->remembered(); });
}

int RoomListModel::litRoomCount() const
{
    return std::count_if(m_rooms.begin(), m_rooms.end(), [](Room *r) { return r->onCount() > 0; });
}

QStringList RoomListModel::litColors() const
{
    return colorsBrightestFirst(m_devices);
}

QVariantList RoomListModel::choices() const
{
    QVariantList out;
    for (const Room *r : m_rooms) {
        if (r->assigned())
            out << QVariantMap{ { QStringLiteral("groupId"), r->groupId() }, { QStringLiteral("name"), r->name() } };
    }
    return out;
}

void RoomListModel::leaveRoom(Device *device)
{
    Room *old = m_roomOf.take(device);
    if (!old)
        return;
    old->m_devices.removeOne(device);
    if (old->m_devices.isEmpty()) {
        const int row = m_rooms.indexOf(old);
        beginRemoveRows({}, row, row);
        m_rooms.removeAt(row);
        endRemoveRows();
        old->deleteLater();
        emit countChanged();
    } else {
        emit old->membersChanged();
        emit old->changed();
    }
}

void RoomListModel::untrack(Device *device)
{
    disconnect(device, nullptr, this, nullptr);
    leaveRoom(device);
    m_devices.removeOne(device);
    emit totalsChanged();
}

void RoomListModel::track(Device *device)
{
    m_devices << device;
    connect(device, &Device::changed, this, [this, device] { place(device); });
    place(device);
}

// Puts the device in the room its group says, creating, re-sorting and removing rooms as needed.
void RoomListModel::place(Device *device)
{
    Room *old = m_roomOf.value(device);
    const QString groupId = device->roomKey();

    if (old && old->groupId() == groupId) {
        if (old->sortDevices())
            emit old->membersChanged();
        resortRoom(old);   // the room's name comes from its devices' group label, which may change
        emit old->changed();
        emit totalsChanged();
        return;
    }

    if (old)
        leaveRoom(device);

    if (!groupId.isEmpty()) {
        Room *room = find(groupId);
        if (room) {
            room->m_devices << device;
            room->sortDevices();
            emit room->membersChanged();
            emit room->changed();
        } else {
            room = new Room(groupId, this);
            room->m_devices << device;
            const int row = insertPosition(room);
            beginInsertRows({}, row, row);
            m_rooms.insert(row, room);
            endInsertRows();
            emit countChanged();
        }
        m_roomOf.insert(device, room);
    }
    emit totalsChanged();
}

int RoomListModel::insertPosition(const Room *room) const
{
    int pos = 0;
    for (const Room *r : m_rooms) {
        if (r == room)
            continue;
        // Unassigned devices come after every named room.
        if (r->assigned() != room->assigned() ? r->assigned() : compareNames(r->name(), room->name()) < 0)
            ++pos;
    }
    return pos;
}

void RoomListModel::resortRoom(Room *room)
{
    const int row = m_rooms.indexOf(room);
    const int target = insertPosition(room);
    if (row == target)
        return;
    beginMoveRows({}, row, row, {}, target > row ? target + 1 : target);
    m_rooms.move(row, target);
    endMoveRows();
}

} // namespace lumen
