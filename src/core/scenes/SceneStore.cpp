#include "SceneStore.h"

#include "Config.h"
#include "devices/DeviceManager.h"
#include "hub/HubLink.h"
#include "lifx/Color.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace lumen {

using namespace lifx;

SceneStore::SceneStore(DeviceManager *manager, HubLink *hub, const QString &oldFile, QObject *parent)
    : QAbstractListModel(parent)
    , m_manager(manager)
    , m_hub(hub)
    , m_oldFile(oldFile)
{
    connect(m_manager, &DeviceManager::requestSettled, this, &SceneStore::lightSettled);
    if (m_hub) {
        connect(m_hub, &HubLink::scenesChanged, this, &SceneStore::readHub);
        connect(m_hub, &HubLink::statusChanged, this, [this] {
            emit canSaveChanged();
            readHub();
            handOver();
        });
        readHub();
        handOver();   // the hub may be there already
    }
}

bool SceneStore::canSave() const
{
    return m_hub && m_hub->keepsScenes();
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
    case CloudRole: return !s.cloudId.isEmpty();
    default: return {};
    }
}

QHash<int, QByteArray> SceneStore::roleNames() const
{
    return { { IdRole, "sceneId" }, { NameRole, "name" }, { FadeRole, "fadeMs" }, { LightCountRole, "lightCount" },
             { OnCountRole, "onCount" }, { ColorsRole, "colors" }, { RoomsRole, "rooms" }, { ModifiedRole, "modified" },
             { CloudRole, "cloud" } };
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

// Serials: "d0:73:d5:00:00:01" here, the hub's Device.id "lifx-d073d5000001" there.
static QString serialOf(const std::string &deviceId)
{
    QString hex = QString::fromStdString(deviceId);
    if (hex.startsWith(QStringLiteral("lifx-")))
        hex = hex.mid(5);
    QStringList pairs;
    for (int i = 0; i + 1 < hex.size(); i += 2)
        pairs << hex.mid(i, 2);
    return pairs.join(QLatin1Char(':'));
}

SceneStore::Scene SceneStore::fromRecord(const hub::SceneRecord &r)
{
    const auto word = [](double fraction) { return quint16(qRound(qBound(0.0, fraction, 1.0) * 65535)); };
    Scene s;
    s.id = QString::fromStdString(r.id);
    s.name = QString::fromStdString(r.name);
    s.fadeMs = r.fadeMs;
    s.created = QDateTime::fromMSecsSinceEpoch(r.created);
    s.modified = QDateTime::fromMSecsSinceEpoch(r.modified);
    for (const hub::SceneLightRecord &l : r.lights) {
        s.lights << Light{ serialOf(l.deviceId), QString::fromStdString(l.label), QString::fromStdString(l.room), l.on,
                           { quint16(qRound(std::fmod(double(l.hue), 360.0) / 360.0 * 65535)), word(l.saturation),
                             word(l.brightness), quint16(qBound(1500, int(l.kelvin), 9000)) },
                           l.fields };
    }
    return s;
}

hub::SceneRecord SceneStore::toRecord(const Scene &s)
{
    hub::SceneRecord r;
    r.id = s.id.toStdString();
    r.name = s.name.left(64).toStdString();
    r.fadeMs = s.fadeMs;
    r.created = s.created.isValid() ? s.created.toMSecsSinceEpoch() : 0;
    r.modified = s.modified.isValid() ? s.modified.toMSecsSinceEpoch() : 0;
    for (const Light &l : s.lights) {
        hub::SceneLightRecord out;
        out.deviceId = ("lifx-" + QString(l.serial).remove(QLatin1Char(':')).toLower()).toStdString();
        out.label = l.label.left(64).toStdString();
        out.room = l.room.left(64).toStdString();
        out.fields = l.fields;
        out.on = l.powered;
        out.hue = float(l.color.hue / 65535.0 * 360.0);
        out.saturation = float(l.color.saturation / 65535.0);
        out.brightness = float(l.color.brightness / 65535.0);
        out.kelvin = qBound(1500, int(l.color.kelvin), 9000);
        r.lights.push_back(out);
    }
    return r;
}

QString SceneStore::capture(const QString &name, const QStringList &groupIds, int fadeMs)
{
    hub::SceneRecord r;
    r.id = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    r.name = (name.trimmed().isEmpty() ? tr("Untitled scene") : name.trimmed()).left(64).toStdString();
    r.fadeMs = qMax(0, fadeMs);
    std::vector<std::string> rooms;
    for (const QString &g : groupIds)
        rooms.push_back(("lifx-" + g).toStdString());
    return canSave() && m_hub->sendScene(hub::SceneAction::Capture, r, rooms) ? QString::fromStdString(r.id) : QString();
}

void SceneStore::update(const QString &id)
{
    const Scene *s = scene(id);
    if (!s || !s->cloudId.isEmpty() || !canSave())
        return;
    hub::SceneRecord r;
    r.id = id.toStdString();
    m_hub->sendScene(hub::SceneAction::Recapture, r);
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

    // The hub notes how the scene's lights are now, so turning the scene off puts them back. It
    // takes a hold command before light commands that came with it.
    if (canSave())
        m_hub->holdScene(id);

    QStringList missing;
    for (const Light &l : s.lights) {
        const Device *d = m_manager->find(l.serial);
        if (!d || !d->online()) {
            missing << l.serial;
            continue;
        }
        // The parts this scene sets, over what the light has now.
        Hsbk c = d->targetHsbk();
        if (l.fields & Hue) c.hue = l.color.hue;
        if (l.fields & Saturation) c.saturation = l.color.saturation;
        if (l.fields & Brightness) c.brightness = l.color.brightness;
        if (l.fields & Kelvin) c.kelvin = l.color.kelvin;
        const bool setsColor = l.fields & (Hue | Saturation | Brightness | Kelvin);
        const bool setsPower = l.fields & Power;
        m_outstanding.insert(l.serial, int(setsColor) + int(setsPower));
        if (m_outstanding.value(l.serial) == 0) {
            missing << l.serial;   // nothing to do for it; counted as done below
            m_outstanding.remove(l.serial);
            continue;
        }
        // Colour first, instantly if the light is off so it never shows its old colour, then fade
        // it on (or off). A light the scene leaves off still gets its colour, ready for next time,
        // as LIFX does.
        if (setsColor)
            m_manager->setColor(l.serial, c.hue / 65535.0 * 360.0, c.saturation / 65535.0, c.brightness / 65535.0,
                                c.kelvin, d->powered() ? s.fadeMs : 0, m_manager->reliable());
        if (setsPower)
            m_manager->setPower(l.serial, l.powered, s.fadeMs, m_manager->reliable());
    }
    for (const QString &serial : std::as_const(missing)) {
        const Device *d = m_manager->find(serial);
        finishLight(serial, d && d->online());   // online but nothing to change is a success
    }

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
    const Scene *s = scene(id);
    if (!s || name.trimmed().isEmpty() || !s->cloudId.isEmpty() || !canSave())
        return;
    Scene changed = *s;
    changed.name = name.trimmed();
    m_hub->sendScene(hub::SceneAction::Put, toRecord(changed));
}

void SceneStore::setFade(const QString &id, int fadeMs)
{
    const Scene *s = scene(id);
    if (!s)
        return;
    if (!s->cloudId.isEmpty()) {
        // The fade is ours to choose, for the cloud's scenes too; it lasts while Lumen runs.
        m_cloudFade.insert(id, qMax(0, fadeMs));
        for (Scene &c : m_cloud) {
            if (c.id == id)
                c.fadeMs = qMax(0, fadeMs);
        }
        rebuild();
        return;
    }
    if (!canSave())
        return;
    Scene changed = *s;
    changed.fadeMs = qMax(0, fadeMs);
    m_hub->sendScene(hub::SceneAction::Put, toRecord(changed));
}

void SceneStore::remove(const QString &id)
{
    const Scene *s = scene(id);
    if (!s || !s->cloudId.isEmpty() || !canSave())
        return;
    hub::SceneRecord r;
    r.id = id.toStdString();
    m_hub->sendScene(hub::SceneAction::Remove, r);
}

void SceneStore::setCloudScenes(const QList<ImportedScene> &imported)
{
    const auto toWord = [](double fraction) { return quint16(qRound(qBound(0.0, fraction, 1.0) * 65535)); };

    QList<Scene> cloud;
    for (const ImportedScene &in : imported) {
        Scene s;
        s.id = QStringLiteral("cloud:") + in.uuid;
        s.cloudId = in.uuid;
        s.name = in.name;
        s.created = s.modified = in.updated;
        s.fadeMs = m_cloudFade.value(s.id, s.fadeMs);   // the fade is ours to choose
        for (const ImportedState &st : in.states) {
            // Expand the selector to lights; later entries override earlier ones for a light.
            const auto [kind, value] = [&] {
                const qsizetype colon = st.selector.indexOf(QLatin1Char(':'));
                return colon < 0 ? std::pair(st.selector, QString()) : std::pair(st.selector.left(colon), st.selector.mid(colon + 1));
            }();
            for (const Device *d : m_manager->devices()) {
                const QString compact = d->serialString().remove(QLatin1Char(':'));
                const bool match = kind == QLatin1String("all")
                    || (kind == QLatin1String("id") && value.compare(compact, Qt::CaseInsensitive) == 0)
                    || (kind == QLatin1String("group_id") && value == d->groupId())
                    || (kind == QLatin1String("location_id") && value == d->locationId())
                    || (kind == QLatin1String("label") && value == d->label());
                if (!match)
                    continue;
                Light light{ d->serialString(), d->label(), d->group(), st.powered,
                             { quint16(qRound(std::fmod(st.hue, 360.0) / 360.0 * 65535)) , toWord(st.saturation),
                               toWord(st.brightness), quint16(st.kelvin) },
                             st.fields };
                const auto existing = std::find_if(s.lights.begin(), s.lights.end(), [&](const Light &l) { return l.serial == light.serial; });
                if (existing != s.lights.end())
                    *existing = light;
                else
                    s.lights << light;
            }
        }
        cloud << s;
    }

    m_cloud = cloud;
    rebuild();
}

void SceneStore::setLumenScenes(const QList<Scene> &scenes)
{
    m_lumen = scenes;
    std::stable_sort(m_lumen.begin(), m_lumen.end(), [](const Scene &a, const Scene &b) { return a.created < b.created; });
    rebuild();
}

void SceneStore::rebuild()
{
    beginResetModel();
    m_scenes = m_cloud + m_lumen;   // the account's scenes first, then Lumen's own
    endResetModel();
    emit countChanged();
}

void SceneStore::readHub()
{
    QList<Scene> scenes;
    for (const hub::SceneRecord &r : m_hub->scenes())
        scenes << fromRecord(r);
    setLumenScenes(scenes);

    // Handed over and now kept by the hub: the old file can go.
    if (!m_handingOver.isEmpty()) {
        m_handingOver.removeIf([this](const QString &id) { return m_hub->scenes().contains(id); });
        if (m_handingOver.isEmpty()) {
            QFile::remove(m_oldFile + QStringLiteral(".moved-to-hub"));
            QFile::rename(m_oldFile, m_oldFile + QStringLiteral(".moved-to-hub"));
            qInfo("Lumen: scenes are on Lumen Hub now; set aside %s", qPrintable(m_oldFile));
        }
    }
}

// Scenes from before the hub kept them: sent to the hub, once it's there to take them. The file
// stays until every one of them comes back from the hub, so none is lost to a hub that's gone.
void SceneStore::handOver()
{
    if (m_oldFile.isEmpty() || !m_handingOver.isEmpty() || !canSave() || !QFile::exists(m_oldFile))
        return;
    QFile file(m_oldFile);
    if (!file.open(QIODevice::ReadOnly))
        return;
    bool failed = false;
    for (const QJsonValue &v : QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("scenes")).toArray()) {
        const QJsonObject o = v.toObject();
        if (!o.value(QStringLiteral("cloudId")).toString().isEmpty())
            continue;   // the cloud's; it has them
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
                                 quint16(hsbk.at(3).toInt(3500)) },
                               quint8(l.value(QStringLiteral("fields")).toInt(AllFields)) };
        }
        if (s.id.isEmpty() || m_hub->scenes().contains(s.id))
            continue;
        if (m_hub->sendScene(hub::SceneAction::Put, toRecord(s)))
            m_handingOver << s.id;
        else
            failed = true;   // tried again when the hub's status next changes
    }
    if (failed) {
        m_handingOver.clear();
    } else if (m_handingOver.isEmpty()) {
        // Nothing left to hand over (all there already, or none): set the file aside now.
        QFile::remove(m_oldFile + QStringLiteral(".moved-to-hub"));
        QFile::rename(m_oldFile, m_oldFile + QStringLiteral(".moved-to-hub"));
    } else {
        qInfo("Lumen: handing %d scenes to Lumen Hub", int(m_handingOver.size()));
    }
}

namespace {

QVariantMap lightMap(const SceneStore::Light &l, bool online)
{
    return {
        { QStringLiteral("serial"), l.serial },
        { QStringLiteral("label"), l.label },
        { QStringLiteral("room"), l.room },
        { QStringLiteral("online"), online },
        { QStringLiteral("powered"), l.powered },
        { QStringLiteral("hue"), l.color.hue / 65535.0 * 360.0 },
        { QStringLiteral("saturation"), l.color.saturation / 65535.0 },
        { QStringLiteral("brightness"), l.color.brightness / 65535.0 },
        { QStringLiteral("kelvin"), int(l.color.kelvin) },
        { QStringLiteral("fields"), int(l.fields) },
    };
}

SceneStore::Light lightFrom(const QVariantMap &m)
{
    SceneStore::Light l;
    l.serial = m.value(QStringLiteral("serial")).toString();
    l.label = m.value(QStringLiteral("label")).toString();
    l.room = m.value(QStringLiteral("room")).toString();
    l.powered = m.value(QStringLiteral("powered")).toBool();
    const auto word = [](double fraction) { return quint16(std::lround(std::clamp(fraction, 0.0, 1.0) * 65535.0)); };
    l.color.hue = word(std::fmod(std::fmod(m.value(QStringLiteral("hue")).toDouble(), 360.0) + 360.0, 360.0) / 360.0);
    l.color.saturation = word(m.value(QStringLiteral("saturation")).toDouble());
    l.color.brightness = word(m.value(QStringLiteral("brightness")).toDouble());
    l.color.kelvin = quint16(std::clamp(m.value(QStringLiteral("kelvin")).toInt(), 1500, 9000));
    l.fields = quint8(m.value(QStringLiteral("fields"), int(SceneStore::AllFields)).toInt() & SceneStore::AllFields);
    return l;
}

} // namespace

QVariantList SceneStore::lights(const QString &id) const
{
    QVariantList out;
    if (const Scene *s = scene(id)) {
        for (const Light &l : s->lights) {
            const Device *d = m_manager->find(l.serial);
            out << lightMap(l, d && d->online());
        }
    }
    return out;
}

QVariantMap SceneStore::lightNow(const QString &serial) const
{
    const Device *d = m_manager->find(serial);
    if (!d)
        return {};
    Light l;
    l.serial = d->serialString();
    l.label = d->label();
    l.room = d->group();
    l.powered = d->targetPowered();
    l.color = d->targetHsbk();
    l.fields = AllFields;
    return lightMap(l, d->online());
}

void SceneStore::preview(const QVariantList &lights, int fadeMs)
{
    for (const QVariant &v : lights) {
        const Light l = lightFrom(v.toMap());
        const Device *d = m_manager->find(l.serial);
        if (!d || !d->online())
            continue;
        Hsbk c = d->targetHsbk();
        if (l.fields & Hue) c.hue = l.color.hue;
        if (l.fields & Saturation) c.saturation = l.color.saturation;
        if (l.fields & Brightness) c.brightness = l.color.brightness;
        if (l.fields & Kelvin) c.kelvin = l.color.kelvin;
        if (l.fields & (Hue | Saturation | Brightness | Kelvin))
            m_manager->setColor(l.serial, c.hue / 65535.0 * 360.0, c.saturation / 65535.0, c.brightness / 65535.0,
                                c.kelvin, d->powered() ? fadeMs : 0, m_manager->reliable());
        if (l.fields & Power)
            m_manager->setPower(l.serial, l.powered, fadeMs, m_manager->reliable());
    }
}

bool SceneStore::save(const QString &id, const QString &name, int fadeMs, const QVariantList &lights)
{
    const Scene *s = scene(id);
    if (!s || !s->cloudId.isEmpty() || !canSave())
        return false;
    Scene changed = *s;
    if (!name.trimmed().isEmpty())
        changed.name = name.trimmed();
    changed.fadeMs = qMax(0, fadeMs);
    changed.lights.clear();
    for (const QVariant &v : lights) {
        const Light l = lightFrom(v.toMap());
        if (!l.serial.isEmpty())
            changed.lights << l;
    }
    return m_hub->sendScene(hub::SceneAction::Put, toRecord(changed));
}

} // namespace lumen

