#include "HubLink.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QSysInfo>
#include <QUuid>

#include <algorithm>

namespace lumen {

namespace {
QString text(const std::string &s)
{
    return QString::fromStdString(s);
}
} // namespace

HubLink::HubLink(bool persistent, const QString &qosFile, QObject *parent)
    : QObject(parent)
    , m_persistent(persistent)
    , m_qosFile(qosFile)
{
    if (m_persistent) {
        QSettings s;
        m_enabled = s.value(QStringLiteral("hub/enabled"), true).toBool();
        m_domain = s.value(QStringLiteral("hub/domain"), kDefaultDomain).toInt();
        m_address = s.value(QStringLiteral("hub/address")).toString();
    }

    // Nexus calls this on its own threads; the records are read on ours. Bursts make one drain.
    m_bus.onActivity = [this] {
        if (!m_drainQueued.exchange(true))
            QMetaObject::invokeMethod(this, &HubLink::drain, Qt::QueuedConnection);
    };
    reopen();
}

HubLink::~HubLink()
{
    m_bus.close();   // before anything Nexus's threads could reach goes away
}

void HubLink::setEnabled(bool enabled)
{
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    save();
    reopen();
}

void HubLink::setDomain(int domain)
{
    domain = std::clamp(domain, 0, 232);
    if (domain == m_domain)
        return;
    m_domain = domain;
    save();
    reopen();
}

void HubLink::setAddress(const QString &address)
{
    const QString trimmed = address.trimmed();
    if (trimmed == m_address)
        return;
    m_address = trimmed;
    save();
    reopen();
}

void HubLink::save()
{
    if (m_persistent) {
        QSettings s;
        s.setValue(QStringLiteral("hub/enabled"), m_enabled);
        s.setValue(QStringLiteral("hub/domain"), m_domain);
        s.setValue(QStringLiteral("hub/address"), m_address);
    }
    emit settingsChanged();
}

QString HubLink::status() const
{
    if (!available() || !m_enabled)
        return QStringLiteral("off");
    if (!m_error.isEmpty())
        return QStringLiteral("error");
    return m_present ? QStringLiteral("connected") : QStringLiteral("looking");
}

void HubLink::reopen()
{
    m_bus.close();
    m_devices.clear();
    m_rooms.clear();
    m_states.clear();
    m_targets.clear();
    m_schedules.clear();
    m_scenes.clear();
    m_place = {};
    m_present = false;
    m_keepsScenes = false;
    m_error.clear();

    if (available() && m_enabled) {
        hub::Bus::Options o;
        o.domain = m_domain;
        o.participant = "lumen";
        // Multicast finds the hub on a wired network. The address is for a hub multicast doesn't
        // reach (one on Wi-Fi, most often): Lumen then announces itself to it directly.
        if (!m_address.isEmpty()) {
            o.peers.push_back(m_address.toStdString());
            o.qosFile = m_qosFile.toStdString();
        }
        QDir().mkpath(QFileInfo(m_qosFile).absolutePath());
        std::string error;
        if (!m_bus.open(o, &error))
            m_error = text(error);
    }
    emit statusChanged();   // not removed(): the lights are still there, only the link changed
}

void HubLink::drain()
{
    m_drainQueued = false;
    const hub::Updates u = m_bus.take();
    QSet<QString> changed;

    for (const hub::DeviceRecord &d : u.devices) {
        m_devices.insert(text(d.id), d);
        changed << text(d.id);
    }
    for (const hub::StateRecord &s : u.states) {
        m_states.insert(text(s.deviceId), s);
        changed << text(s.deviceId);
    }
    for (const hub::TargetRecord &t : u.targets) {
        m_targets.insert(text(t.deviceId), t);
        changed << text(t.deviceId);
    }
    // A room renamed changes every light in it.
    QSet<QString> rooms;
    for (const hub::RoomRecord &r : u.rooms) {
        m_rooms.insert(text(r.id), r);
        rooms << text(r.id);
    }
    for (const std::string &id : u.goneRooms) {
        m_rooms.remove(text(id));
        rooms << text(id);
    }
    if (!rooms.isEmpty()) {
        for (auto it = m_devices.cbegin(); it != m_devices.cend(); ++it) {
            if (rooms.contains(text(it->roomId)))
                changed << it.key();
        }
    }

    QStringList gone;
    for (const std::string &id : u.goneDevices) {
        m_devices.remove(text(id));
        m_states.remove(text(id));
        m_targets.remove(text(id));
        changed.remove(text(id));
        gone << text(id);
    }

    bool automations = !u.places.empty() || !u.schedules.empty() || !u.goneSchedules.empty();
    for (const hub::PlaceRecord &p : u.places)
        m_place = p;
    for (const hub::ScheduleRecord &s : u.schedules)
        m_schedules.insert(text(s.id), s);
    for (const std::string &id : u.goneSchedules)
        m_schedules.remove(text(id));

    const bool scenes = !u.scenes.empty() || !u.goneScenes.empty();
    for (const hub::SceneRecord &s : u.scenes)
        m_scenes.insert(text(s.id), s);
    for (const std::string &id : u.goneScenes)
        m_scenes.remove(text(id));

    const bool present = m_bus.hubPresent();
    const bool keepsScenes = m_bus.hubKeepsScenes();
    const bool statusMoved = present != m_present || keepsScenes != m_keepsScenes || !u.devices.empty() || !gone.isEmpty();
    m_present = present;
    m_keepsScenes = keepsScenes;
    if (!changed.isEmpty())
        emit updated(changed);
    if (!gone.isEmpty())
        emit removed(gone);
    if (statusMoved)
        emit statusChanged();
    if (automations)
        emit automationsChanged();
    if (scenes)
        emit scenesChanged();
}

const hub::RoomRecord *HubLink::room(const QString &id) const
{
    const auto it = m_rooms.constFind(id);
    return it == m_rooms.cend() ? nullptr : &*it;
}

const hub::StateRecord *HubLink::state(const QString &deviceId) const
{
    const auto it = m_states.constFind(deviceId);
    return it == m_states.cend() ? nullptr : &*it;
}

const hub::TargetRecord *HubLink::target(const QString &deviceId) const
{
    const auto it = m_targets.constFind(deviceId);
    return it == m_targets.cend() ? nullptr : &*it;
}

bool HubLink::send(hub::Command command)
{
    if (!m_present)
        return false;
    command.client = ("Lumen on " + QSysInfo::machineHostName()).toStdString();
    command.sentAt = QDateTime::currentMSecsSinceEpoch();
    return m_bus.send(command);
}

// ---- Automations --------------------------------------------------------------------------------

namespace {
const char *const kKinds[] = { "time", "sunrise", "sunset", "dawn", "dusk" };

QString kindName(int32_t kind)
{
    return QString::fromLatin1(kKinds[std::clamp(kind, 0, 4)]);
}

int32_t kindOf(const QString &name)
{
    for (int32_t i = 0; i < 5; ++i) {
        if (name == QLatin1String(kKinds[i]))
            return i;
    }
    return 0;
}
} // namespace

QVariantMap HubLink::scheduleMap(const hub::ScheduleRecord &s)
{
    QStringList targets;
    for (const std::string &t : s.targets)
        targets << text(t);
    return {
        { QStringLiteral("id"), text(s.id) },
        { QStringLiteral("name"), text(s.name) },
        { QStringLiteral("enabled"), s.enabled },
        { QStringLiteral("days"), int(s.days) },
        { QStringLiteral("atKind"), kindName(s.at.kind) },
        { QStringLiteral("atMinutes"), s.at.minutes },
        { QStringLiteral("turnOn"), s.turnOn },
        { QStringLiteral("brightness"), s.setBrightness ? QVariant(double(s.brightness)) : QVariant() },
        { QStringLiteral("hue"), s.setHue ? QVariant(double(s.hue)) : QVariant() },
        { QStringLiteral("saturation"), s.setSaturation ? QVariant(double(s.saturation)) : QVariant() },
        { QStringLiteral("kelvin"), s.setKelvin ? QVariant(s.kelvin) : QVariant() },
        { QStringLiteral("fadeMs"), s.fadeMs },
        { QStringLiteral("targets"), targets },
        { QStringLiteral("offAfterMinutes"), s.offAfterMinutes },
        { QStringLiteral("offAtKind"), s.hasOffAt ? kindName(s.offAt.kind) : QString() },
        { QStringLiteral("offAtMinutes"), s.offAt.minutes },
        { QStringLiteral("nextOn"), double(s.nextOn) },
        { QStringLiteral("nextOff"), double(s.nextOff) },
        { QStringLiteral("lastRun"), double(s.lastRun) },
    };
}

hub::ScheduleRecord HubLink::scheduleRecord(const QVariantMap &m)
{
    const auto set = [&m](const char *key) { return m.contains(QLatin1String(key)) && !m.value(QLatin1String(key)).isNull(); };
    hub::ScheduleRecord s;
    s.id = m.value(QStringLiteral("id")).toString().toStdString();
    s.name = m.value(QStringLiteral("name")).toString().left(64).toStdString();
    s.enabled = m.value(QStringLiteral("enabled"), true).toBool();
    s.days = uint8_t(m.value(QStringLiteral("days"), 0x7F).toInt() & 0x7F);
    s.at = { kindOf(m.value(QStringLiteral("atKind")).toString()), m.value(QStringLiteral("atMinutes")).toInt() };
    s.turnOn = m.value(QStringLiteral("turnOn"), true).toBool();
    s.setBrightness = set("brightness");
    s.brightness = m.value(QStringLiteral("brightness")).toFloat();
    s.setHue = set("hue");
    s.hue = m.value(QStringLiteral("hue")).toFloat();
    s.setSaturation = set("saturation");
    s.saturation = m.value(QStringLiteral("saturation")).toFloat();
    s.setKelvin = set("kelvin");
    s.kelvin = m.value(QStringLiteral("kelvin")).toInt();
    s.fadeMs = m.value(QStringLiteral("fadeMs"), -1).toInt();
    for (const QVariant &t : m.value(QStringLiteral("targets")).toList())
        s.targets.push_back(t.toString().toStdString());
    s.offAfterMinutes = m.value(QStringLiteral("offAfterMinutes")).toInt();
    const QString offKind = m.value(QStringLiteral("offAtKind")).toString();
    s.hasOffAt = !offKind.isEmpty();
    s.offAt = { kindOf(offKind), m.value(QStringLiteral("offAtMinutes")).toInt() };
    return s;
}

QVariantList HubLink::schedules() const
{
    QList<const hub::ScheduleRecord *> list;
    for (const hub::ScheduleRecord &s : m_schedules)
        list << &s;
    // Soonest first; ones that won't run (disabled, no days) after, by name.
    std::sort(list.begin(), list.end(), [](const hub::ScheduleRecord *a, const hub::ScheduleRecord *b) {
        if ((a->nextOn == 0) != (b->nextOn == 0))
            return a->nextOn != 0;
        if (a->nextOn != b->nextOn)
            return a->nextOn < b->nextOn;
        return QString::compare(text(a->name), text(b->name), Qt::CaseInsensitive) < 0;
    });
    QVariantList out;
    for (const hub::ScheduleRecord *s : list)
        out << scheduleMap(*s);
    return out;
}

QVariantMap HubLink::place() const
{
    return {
        { QStringLiteral("known"), m_place.known },
        { QStringLiteral("latitude"), m_place.latitude },
        { QStringLiteral("longitude"), m_place.longitude },
        { QStringLiteral("timeZone"), text(m_place.timeZone) },
        { QStringLiteral("label"), text(m_place.label) },
        { QStringLiteral("sunrise"), double(m_place.sunrise) },
        { QStringLiteral("sunset"), double(m_place.sunset) },
        { QStringLiteral("dawn"), double(m_place.dawn) },
        { QStringLiteral("dusk"), double(m_place.dusk) },
    };
}

bool HubLink::saveSchedule(const QVariantMap &schedule)
{
    return m_present && m_bus.sendSchedule(("Lumen on " + QSysInfo::machineHostName()).toStdString(), scheduleRecord(schedule), false);
}

bool HubLink::removeSchedule(const QString &id)
{
    hub::ScheduleRecord s;
    s.id = id.toStdString();
    return m_present && m_bus.sendSchedule(("Lumen on " + QSysInfo::machineHostName()).toStdString(), s, true);
}

bool HubLink::sendScene(hub::SceneAction action, const hub::SceneRecord &scene, const std::vector<std::string> &rooms)
{
    return keepsScenes() && m_bus.sendScene(("Lumen on " + QSysInfo::machineHostName()).toStdString(), action, scene, rooms);
}

bool HubLink::setPlace(double latitude, double longitude, const QString &timeZone, const QString &label)
{
    hub::PlaceRecord p;
    p.known = true;
    p.latitude = latitude;
    p.longitude = longitude;
    p.timeZone = timeZone.toStdString();
    p.label = label.left(64).toStdString();
    return m_present && m_bus.sendPlace(("Lumen on " + QSysInfo::machineHostName()).toStdString(), p);
}

QString HubLink::newScheduleId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace lumen
