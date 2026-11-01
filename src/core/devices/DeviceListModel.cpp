#include "DeviceListModel.h"
#include "DeviceManager.h"

namespace lumen {

namespace {

bool lessThan(const Device *a, const Device *b)
{
    // Devices whose group hasn't been read yet sort last rather than as an empty first section.
    const bool aKnown = !a->group().isEmpty(), bKnown = !b->group().isEmpty();
    if (aKnown != bKnown)
        return aKnown;
    if (const int c = compareNames(a->group(), b->group()))
        return c < 0;
    if (const int c = compareNames(a->label(), b->label()))
        return c < 0;
    return a->serialString() < b->serialString();
}

} // namespace

DeviceListModel::DeviceListModel(DeviceManager *manager, QObject *parent)
    : QAbstractListModel(parent)
{
    for (Device *d : manager->devices())
        add(d);
    connect(manager, &DeviceManager::deviceAdded, this, &DeviceListModel::add);
    connect(manager, &DeviceManager::deviceRemoved, this, &DeviceListModel::remove);
}

int DeviceListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant DeviceListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    Device *d = m_rows.at(index.row());
    switch (role) {
    case DeviceRole: return QVariant::fromValue(d);
    case LabelRole: return d->label();
    case GroupRole:
        return d->roomKey().isEmpty() ? tr("Finding room…") : d->roomKey() == Device::kNoRoom ? tr("Not in a room") : d->group();
    case SerialRole: return d->serialString();
    default: return {};
    }
}

QHash<int, QByteArray> DeviceListModel::roleNames() const
{
    return { { DeviceRole, "device" }, { LabelRole, "label" }, { GroupRole, "group" }, { SerialRole, "serial" } };
}

int DeviceListModel::sortedPosition(const Device *device, int ignoreRow) const
{
    int pos = 0;
    for (int i = 0; i < m_rows.size(); ++i) {
        if (i != ignoreRow && lessThan(m_rows.at(i), device))
            ++pos;
    }
    return pos;
}

void DeviceListModel::remove(Device *device)
{
    const int row = m_rows.indexOf(device);
    if (row < 0)
        return;
    disconnect(device, nullptr, this, nullptr);
    beginRemoveRows({}, row, row);
    m_rows.removeAt(row);
    endRemoveRows();
    emit countChanged();
}

void DeviceListModel::add(Device *device)
{
    const int pos = sortedPosition(device, -1);
    beginInsertRows({}, pos, pos);
    m_rows.insert(pos, device);
    endInsertRows();
    emit countChanged();
    connect(device, &Device::changed, this, [this, device] { onDeviceChanged(device); });
}

void DeviceListModel::onDeviceChanged(Device *device)
{
    int row = m_rows.indexOf(device);
    if (row < 0)
        return;

    const int target = sortedPosition(device, row);
    if (target != row) {
        // beginMoveRows wants the destination index as it is *before* the row is removed.
        beginMoveRows({}, row, row, {}, target > row ? target + 1 : target);
        m_rows.move(row, target);
        endMoveRows();
        row = target;
    }
    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx);
}

} // namespace lumen
