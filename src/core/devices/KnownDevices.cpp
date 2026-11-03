#include "KnownDevices.h"

#include "DeviceManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

#include <algorithm>

namespace lumen {

KnownDevices::KnownDevices(DeviceManager *manager, const QString &file, QObject *parent)
    : QObject(parent)
    , m_manager(manager)
    , m_file(file)
{
    m_pending.setSingleShot(true);
    m_pending.setInterval(2000);
    connect(&m_pending, &QTimer::timeout, this, &KnownDevices::save);

    load();

    auto watch = [this](Device *d) { connect(d, &Device::changed, this, &KnownDevices::scheduleSave); };
    for (Device *d : m_manager->devices())
        watch(d);
    connect(m_manager, &DeviceManager::deviceAdded, this, [this, watch](Device *d) {
        watch(d);
        scheduleSave();
    });
    connect(m_manager, &DeviceManager::deviceRemoved, this, [this](Device *d) {
        if (m_records.remove(d->serialString())) {
            m_dirty = true;
            save();
        }
    });
    scheduleSave();
}

KnownDevices::~KnownDevices()
{
    save();
}

void KnownDevices::load()
{
    if (m_file.isEmpty())
        return;
    QFile file(m_file);
    if (!file.open(QIODevice::ReadOnly))
        return;
    for (const QJsonValue &v : QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("devices")).toArray()) {
        const QJsonObject o = v.toObject();
        const QString serial = o.value(QStringLiteral("serial")).toString().toLower();
        if (serial.isEmpty())
            continue;
        m_records.insert(serial, o);
        m_manager->restore(o);
    }
}

void KnownDevices::scheduleSave()
{
    if (!m_pending.isActive())
        m_pending.start();
}

void KnownDevices::save()
{
    m_pending.stop();
    for (const Device *d : m_manager->devices()) {
        // A remembered light keeps the record it was restored from; one that has told us nothing
        // yet (a sweep reply, say) isn't worth keeping.
        if (d->remembered() || (d->label().isEmpty() && !d->product().known))
            continue;
        const QJsonObject r = DeviceManager::record(d);
        QJsonObject &saved = m_records[d->serialString()];
        if (saved != r) {
            saved = r;
            m_dirty = true;
        }
    }
    if (!m_dirty || m_file.isEmpty())
        return;
    m_dirty = false;

    QStringList serials = m_records.keys();
    std::sort(serials.begin(), serials.end());
    QJsonArray devices;
    for (const QString &serial : std::as_const(serials))
        devices << m_records.value(serial);
    QDir().mkpath(QFileInfo(m_file).absolutePath());
    // Write to a temporary file and swap it in, so a crash mid-save never loses the list.
    QSaveFile file(m_file);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(QJsonObject{ { QStringLiteral("version"), 1 }, { QStringLiteral("devices"), devices } }).toJson());
        file.commit();
    }
}

} // namespace lumen
