#include "HubLink.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QNetworkInterface>
#include <QSettings>
#include <QSysInfo>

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
    m_present = false;
    m_error.clear();

    if (available() && m_enabled) {
        hub::Bus::Options o;
        o.domain = m_domain;
        o.participant = "lumen";
        // Each local network's own broadcast address (192.168.1.255, say): home Wi-Fi carries it when
        // it drops the DDS discovery multicast. Nexus won't send to 255.255.255.255.
        for (const QNetworkInterface &i : QNetworkInterface::allInterfaces()) {
            const auto flags = i.flags();
            if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning)
                || !flags.testFlag(QNetworkInterface::CanBroadcast) || flags.testFlag(QNetworkInterface::IsLoopBack))
                continue;
            for (const QNetworkAddressEntry &e : i.addressEntries()) {
                const std::string broadcast = e.broadcast().toString().toStdString();
                if (e.ip().protocol() == QAbstractSocket::IPv4Protocol && !e.broadcast().isNull()
                    && std::find(o.peers.begin(), o.peers.end(), broadcast) == o.peers.end() && o.peers.size() < 12)
                    o.peers.push_back(broadcast);
            }
        }
        if (!m_address.isEmpty())
            o.peers.push_back(m_address.toStdString());
        o.qosFile = m_qosFile.toStdString();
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

    const bool present = m_bus.hubPresent();
    const bool statusMoved = present != m_present || !u.devices.empty() || !gone.isEmpty();
    m_present = present;
    if (!changed.isEmpty())
        emit updated(changed);
    if (!gone.isEmpty())
        emit removed(gone);
    if (statusMoved)
        emit statusChanged();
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

} // namespace lumen
