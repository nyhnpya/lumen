#include "SceneStore.h"

#include "Config.h"
#include "devices/DeviceManager.h"
#include "lifx/Color.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTimer>
#include <QUuid>

namespace lumen {

using namespace lifx;

SceneStore::SceneStore(DeviceManager *manager, const QString &file, QObject *parent)
    : QAbstractListModel(parent)
    , m_manager(manager)
    , m_file(file)
{
    load();
    connect(m_manager, &DeviceManager::requestSettled, this, &SceneStore::lightSettled);
}

int SceneStore::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_scenes.size();
}

QVariant SceneStore::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_scenes.size())
        return {};
    const Scene &s = m_scenes.at(index.row());
    switch (role) {
    case IdRole: return s.id;
    case NameRole: return s.name;
    case FadeRole: return s.fadeMs;
    case LightCountRole: return s.lights.size();
    case OnCountRole: return int(std::count_if(s.lights.begin(), s.lights.end(), [](const Light &l) { return l.powered; }));
    case ColorsRole: {
        // Brightest lit lights first, for the card's glow.
        QList<Light> lit;
        for (const Light &l : s.lights) {
            if (l.powered)
                lit << l;
        }
        std::stable_sort(lit.begin(), lit.end(), [](const Light &a, const Light &b) { return a.color.brightness > b.color.brightness; });
        QStringList colors;
        for (const Light &l : std::as_const(lit))
            colors << displayColor(l.color);
        return colors;
    }
    case RoomsRole: {
        QStringList rooms;
        for (const Light &l : s.lights) {
            if (!l.room.isEmpty() && !rooms.contains(l.room))
                rooms << l.room;
        }
        rooms.sort(Qt::CaseInsensitive);
        return rooms.join(QStringLiteral(", "));
    }
    case ModifiedRole: return s.modified;
    default: return {};
    }
}

QHash<int, QByteArray> SceneStore::roleNames() const
{
    return { { IdRole, "sceneId" }, { NameRole, "name" }, { FadeRole, "fadeMs" }, { LightCountRole, "lightCount" },
             { OnCountRole, "onCount" }, { ColorsRole, "colors" }, { RoomsRole, "rooms" }, { ModifiedRole, "modified" } };
}

const SceneStore::Scene *SceneStore::scene(const QString &id) const
{
    const int i = indexOf(id);
    return i < 0 ? nullptr : &m_scenes.at(i);
}

int SceneStore::indexOf(const QString &id) const
{
    for (int i = 0; i < m_scenes.size(); ++i) {
        if (m_scenes.at(i).id == id)
            return i;
    }
    return -1;
}

void SceneStore::changedAt(int row)
{
    emit dataChanged(index(row), index(row));
    save();
}

// What the light reports now. Pending requests are deliberately ignored: a scene is what the room
// actually looks like.
SceneStore::Light SceneStore::snapshot(const Device *d) const
{
    return { d->serialString(), d->label(), d->group(), d->powered(), d->hsbk() };
}

QString SceneStore::capture(const QString &name, const QStringList &groupIds, int fadeMs)
{
    Scene s;
    s.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    s.name = name.trimmed().isEmpty() ? tr("Untitled scene") : name.trimmed();
    s.fadeMs = qMax(0, fadeMs);
    s.created = s.modified = QDateTime::currentDateTime();
    for (const Device *d : m_manager->devices()) {
        if (d->online() && (groupIds.isEmpty() || groupIds.contains(d->roomKey())))
            s.lights << snapshot(d);
    }
    beginInsertRows({}, m_scenes.size(), m_scenes.size());
    m_scenes << s;
    endInsertRows();
    emit countChanged();
    save();
    return s.id;
}

void SceneStore::update(const QString &id)
{
    const int i = indexOf(id);
    if (i < 0)
        return;
    Scene &s = m_scenes[i];
    for (Light &l : s.lights) {
        if (const Device *d = m_manager->find(l.serial); d && d->online())
            l = snapshot(d);   // offline lights keep what they had
    }
    s.modified = QDateTime::currentDateTime();
    changedAt(i);
}

void SceneStore::apply(const QString &id)
{
    const int i = indexOf(id);
    if (i < 0)
        return;
    const Scene &s = m_scenes.at(i);
    m_applying = id;
    m_outstanding.clear();
    m_lightFailed.clear();
    m_applyFailed.clear();
    m_applyTotal = s.lights.size();
    m_applyDone = 0;
    emit progressChanged();

    QStringList missing;
    for (const Light &l : s.lights) {
        const Device *d = m_manager->find(l.serial);
        if (!d || !d->online()) {
            missing << l.serial;
            continue;
        }
        if (l.powered) {
            // Colour first, instantly if the light is off so it never shows its old colour, then
            // fade it on.
            m_outstanding.insert(l.serial, 2);
            const Hsbk &c = l.color;
            m_manager->setColor(l.serial, c.hue / 65535.0 * 360.0, c.saturation / 65535.0, c.brightness / 65535.0,
                                c.kelvin, d->powered() ? s.fadeMs : 0, m_manager->reliable());
            m_manager->setPower(l.serial, true, s.fadeMs, m_manager->reliable());
        } else {
            m_outstanding.insert(l.serial, 1);
            m_manager->setPower(l.serial, false, s.fadeMs, m_manager->reliable());
        }
    }
    for (const QString &serial : std::as_const(missing))
        finishLight(serial, false);

    // A request replaced by a newer one (someone changed the light meanwhile) never settles; don't
    // wait for it forever.
    const int deadline = m_manager->config()->value(Config::ReliableDeadlineMs) + s.fadeMs + 5000;
    QTimer::singleShot(deadline, this, [this, id] {
        if (m_applying != id)
            return;
        const QStringList left = m_outstanding.keys();
        for (const QString &serial : left)
            finishLight(serial, false);
    });
}

void SceneStore::lightSettled(Device *device, bool confirmed)
{
    const QString serial = device->serialString();
    auto it = m_outstanding.find(serial);
    if (it == m_outstanding.end())
        return;
    if (!confirmed)
        m_lightFailed[serial] = true;
    if (--it.value() == 0)
        finishLight(serial, !m_lightFailed.value(serial));
}

void SceneStore::finishLight(const QString &serial, bool ok)
{
    m_outstanding.remove(serial);
    if (ok) {
        ++m_applyDone;
    } else if (const Scene *s = scene(m_applying)) {
        const auto light = std::find_if(s->lights.begin(), s->lights.end(), [&](const Light &l) { return l.serial == serial; });
        const Device *d = m_manager->find(serial);
        m_applyFailed << (d && !d->label().isEmpty() ? d->label() : light != s->lights.end() ? light->label : serial);
    }
    if (m_outstanding.isEmpty() && m_applyDone + m_applyFailed.size() >= m_applyTotal) {
        const QString id = m_applying;
        m_applying.clear();
        emit progressChanged();
        emit applied(id, m_applyDone, int(m_applyFailed.size()));
        return;
    }
    emit progressChanged();
}

void SceneStore::rename(const QString &id, const QString &name)
{
    const int i = indexOf(id);
    if (i < 0 || name.trimmed().isEmpty())
        return;
    m_scenes[i].name = name.trimmed();
    m_scenes[i].modified = QDateTime::currentDateTime();
    changedAt(i);
}

void SceneStore::setFade(const QString &id, int fadeMs)
{
    const int i = indexOf(id);
    if (i < 0)
        return;
    m_scenes[i].fadeMs = qMax(0, fadeMs);
    m_scenes[i].modified = QDateTime::currentDateTime();
    changedAt(i);
}

void SceneStore::remove(const QString &id)
{
    const int i = indexOf(id);
    if (i < 0)
        return;
    beginRemoveRows({}, i, i);
    m_scenes.removeAt(i);
    endRemoveRows();
    emit countChanged();
    save();
}

void SceneStore::load()
{
    if (m_file.isEmpty())
        return;
    QFile file(m_file);
    if (!file.open(QIODevice::ReadOnly))
        return;
    for (const QJsonValue &v : QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("scenes")).toArray()) {
        const QJsonObject o = v.toObject();
        Scene s{ o.value(QStringLiteral("id")).toString(), o.value(QStringLiteral("name")).toString(),
                 o.value(QStringLiteral("fadeMs")).toInt(500), {},
                 QDateTime::fromString(o.value(QStringLiteral("created")).toString(), Qt::ISODate),
                 QDateTime::fromString(o.value(QStringLiteral("modified")).toString(), Qt::ISODate) };
        for (const QJsonValue &lv : o.value(QStringLiteral("lights")).toArray()) {
            const QJsonObject l = lv.toObject();
            const QJsonArray hsbk = l.value(QStringLiteral("hsbk")).toArray();
            s.lights << Light{ l.value(QStringLiteral("serial")).toString(), l.value(QStringLiteral("label")).toString(),
                               l.value(QStringLiteral("room")).toString(), l.value(QStringLiteral("on")).toBool(),
                               { quint16(hsbk.at(0).toInt()), quint16(hsbk.at(1).toInt()), quint16(hsbk.at(2).toInt()),
                                 quint16(hsbk.at(3).toInt(3500)) } };
        }
        if (!s.id.isEmpty())
            m_scenes << s;
    }
}

void SceneStore::save() const
{
    if (m_file.isEmpty())
        return;
    QJsonArray scenes;
    for (const Scene &s : m_scenes) {
        QJsonArray lights;
        for (const Light &l : s.lights) {
            lights << QJsonObject{ { QStringLiteral("serial"), l.serial }, { QStringLiteral("label"), l.label },
                                   { QStringLiteral("room"), l.room }, { QStringLiteral("on"), l.powered },
                                   { QStringLiteral("hsbk"), QJsonArray{ l.color.hue, l.color.saturation, l.color.brightness, l.color.kelvin } } };
        }
        scenes << QJsonObject{ { QStringLiteral("id"), s.id }, { QStringLiteral("name"), s.name }, { QStringLiteral("fadeMs"), s.fadeMs },
                               { QStringLiteral("created"), s.created.toString(Qt::ISODate) },
                               { QStringLiteral("modified"), s.modified.toString(Qt::ISODate) }, { QStringLiteral("lights"), lights } };
    }
    QDir().mkpath(QFileInfo(m_file).absolutePath());
    // Write to a temporary file and swap it in, so a crash mid-save never loses the scenes.
    QSaveFile file(m_file);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(QJsonObject{ { QStringLiteral("version"), 1 }, { QStringLiteral("scenes"), scenes } }).toJson());
        file.commit();
    }
}

} // namespace lumen
