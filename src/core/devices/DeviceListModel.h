#pragma once

#include "Device.h"

#include <QAbstractListModel>

namespace lumen {

class DeviceManager;

// All devices sorted by group, then label, so QML views can section by group.
class DeviceListModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role { DeviceRole = Qt::UserRole + 1, LabelRole, GroupRole, SerialRole };

    explicit DeviceListModel(DeviceManager *manager, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return m_rows.size(); }

signals:
    void countChanged();

private:
    void add(Device *device);
    void remove(Device *device);
    void onDeviceChanged(Device *device);
    int sortedPosition(const Device *device, int ignoreRow) const;

    QList<Device *> m_rows;
};

} // namespace lumen
