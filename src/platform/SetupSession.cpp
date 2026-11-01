#include "SetupSession.h"

#include "Config.h"
#include "WifiLink.h"
#include "WifiScanner.h"
#include "devices/DeviceManager.h"
#include "lifx/Discovery.h"
#include "lifx/LanClient.h"
#include "lifx/Messages.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QDateTime>
#include <QThread>

#include <memory>
#include <thread>

namespace lumen {

using namespace lifx;

SetupSession::SetupSession(DeviceManager *manager, Discovery *discovery, LanClient *client, const Config *config,
                           QObject *parent)
    : QObject(parent)
    , m_manager(manager)
    , m_discovery(discovery)
    , m_client(client)
    , m_config(config)
{
    m_rescan.setInterval(1500);
    connect(&m_rescan, &QTimer::timeout, m_discovery, &Discovery::scanNow);
    m_deadline.setSingleShot(true);
    connect(m_discovery, &Discovery::deviceSeen, this, &SetupSession::onDeviceSeen);

    // The light's own traffic goes into the step log, so it tells the whole story on its own.
    // Message names and sizes only: payloads (which include the Wi-Fi password) are never logged.
    connect(m_client, &LanClient::packetSent, this, [this](const Header &h, const QHostAddress &to, quint16, int bytes) {
        if (concernsLight(h.target))
            note(tr("  → %1 to %2, seq %3, %4 B").arg(messageName(h.type), to.toString()).arg(h.sequence).arg(bytes));
    });
    connect(m_client, &LanClient::packetReceived, this, [this](const Packet &p, const QHostAddress &from, quint16) {
        if (concernsLight(p.header.target))
            note(tr("  ← %1 from %2, seq %3").arg(messageName(p.header.type), from.toString()).arg(p.header.sequence));
    });
    connect(m_client, &LanClient::requestFailed, this, [this](const Serial &target, quint16 type) {
        if (concernsLight(target))
            note(tr("  ✕ no reply to %1 after all retries").arg(messageName(type)));
    });
}

bool SetupSession::concernsLight(const Serial &target) const
{
    if (m_state == State::Idle || m_state == State::Done || m_state == State::Failed)
        return false;
    const QString serial = serialToString(target);
    return m_serial.isEmpty() ? WifiScanner::matchesSerial(m_suffix, serial) : serial == m_serial;
}

QString SetupSession::logFile() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/setup.log");
}

QString SetupSession::state() const
{
    static const char *names[] = { "idle", "joining", "finding", "connected", "sending", "returning", "waiting", "done", "failed" };
    return QString::fromLatin1(names[int(m_state)]);
}

bool SetupSession::busy() const
{
    return m_state == State::Joining || m_state == State::Finding || m_state == State::Sending
        || m_state == State::Returning || m_state == State::Waiting;
}

QObject *SetupSession::device() const
{
    return m_serial.isEmpty() ? nullptr : m_manager->find(m_serial);
}

QString SetupSession::currentNetwork() const
{
    return WifiLink::currentNetwork();
}

bool SetupSession::isSecured(const QString &ssid) const
{
    bool secured = true;
    QString error;
    return WifiLink::find(ssid, &secured, &error) ? secured : true;
}

void SetupSession::setState(State state, const QString &message)
{
    m_state = state;
    m_message = message;
    if (!message.isEmpty())
        note(message);
    emit changed();
}

void SetupSession::note(const QString &line)
{
    const QString stamped = QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss.zzz  ")) + line;
    m_log << stamped;
    QDir().mkpath(QFileInfo(logFile()).absolutePath());
    QFile file(logFile());
    if (file.open(QIODevice::Append | QIODevice::Text))
        file.write((stamped + QLatin1Char('\n')).toUtf8());
    emit changed();
}

void SetupSession::offThread(std::function<QString()> work, std::function<void(const QString &)> done)
{
    QPointer<SetupSession> self(this);
    std::thread([self, work = std::move(work), done = std::move(done)] {
        const QString error = work();
        QMetaObject::invokeMethod(qApp, [self, done, error] {
            if (self)
                done(error);
        }, Qt::QueuedConnection);
    }).detach();
}

void SetupSession::connectTo(const QString &setupNetwork)
{
    if (busy() || m_state == State::Connected)
        return;
    const auto parsed = WifiScanner::parseSetupNetwork(setupNetwork);
    if (!parsed) {
        fail(tr("“%1” isn't a LIFX setup network.").arg(setupNetwork), false);
        return;
    }
    m_log.clear();
    note(tr("=== %1 · Lumen setup session for “%2”").arg(QDateTime::currentDateTime().toString(Qt::ISODate), setupNetwork));
    m_setupNetwork = setupNetwork;
    m_suffix = parsed->macSuffix;
    m_serial.clear();
    m_setupAddress.clear();
    m_homeNetwork = WifiLink::currentNetwork();
    note(tr("This computer is on “%1”.").arg(m_homeNetwork.isEmpty() ? tr("no Wi-Fi network") : m_homeNetwork));
    setState(State::Joining, tr("Joining “%1”…").arg(setupNetwork));

    offThread([setupNetwork] {
        QString error;
        return WifiLink::join(setupNetwork, {}, &error) ? QString() : error;
    }, [this](const QString &error) {
        if (!error.isEmpty()) {
            fail(error, true);
            return;
        }
        setState(State::Finding, tr("Joined. Looking for the light…"));
        m_discovery->scanNow();
        m_rescan.start();
        QObject::disconnect(&m_deadline, nullptr, this, nullptr);
        connect(&m_deadline, &QTimer::timeout, this, [this] {
            if (m_state == State::Finding)
                fail(tr("Joined “%1”, but the light didn't answer.").arg(m_setupNetwork), true);
        });
        m_deadline.start(m_config ? m_config->value(Config::SetupFindTimeoutMs) : 20'000);
    });
}

void SetupSession::onDeviceSeen(const Serial &serial, const Endpoint &endpoint)
{
    const QString serialText = serialToString(serial);
    if (m_state == State::Finding && WifiScanner::matchesSerial(m_suffix, serialText)) {
        m_rescan.stop();
        m_deadline.stop();
        m_serial = serialText;
        m_setupAddress = endpoint.address;
        setState(State::Connected, tr("Found it at %1 (%2). Blink it or switch it to check which light it is.")
                                       .arg(endpoint.address.toString(), serialText));
    } else if (m_state == State::Waiting && serialText == m_serial && endpoint.address != m_setupAddress) {
        m_rescan.stop();
        m_deadline.stop();
        note(tr("It answered from %1 on your network.").arg(endpoint.address.toString()));
        finishSetup();
    }
}

void SetupSession::sendWifi(const QString &ssid, const QString &password, int security, const QString &label,
                            const QString &groupId, const QString &groupLabel)
{
    if (m_state != State::Connected)
        return;
    Device *light = m_manager->find(m_serial);
    const QByteArray payload = encodeSetAccessPoint({ ssid, password, static_cast<WifiSecurity>(security) });
    if (!light || payload.isEmpty()) {
        fail(light ? tr("The network name must be 1–32 bytes and the password at most 64.") : tr("Lost track of the light."), true);
        return;
    }
    m_targetNetwork = ssid;
    m_targetPassword = password;
    m_label = label.trimmed();
    m_groupId = groupId;
    m_groupLabel = groupLabel;
    setState(State::Sending, tr("Sending the details of “%1”…").arg(ssid));

    LanClient::Request request;
    request.target = light->serial();
    request.endpoint = light->endpoint();
    request.type = +MessageType::SetAccessPoint;
    request.payload = payload;
    request.await = LanClient::Await::Ack;
    request.timeoutMs = m_config ? m_config->value(Config::ReplyTimeoutMs) : 250;
    request.retries = m_config ? m_config->value(Config::SetAckRetries) : 2;
    request.onReply = [this](const Packet &) { note(tr("The light acknowledged.")); watchDeparture(); };
    request.onFailure = [this] {
        note(tr("No acknowledgement. It may have switched networks already."));
        watchDeparture();
    };
    m_client->send(std::move(request));
}

void SetupSession::fetchSavedPassword(const QString &ssid)
{
    // The approval prompt blocks the calling thread, so keep it off the UI thread.
    auto password = std::make_shared<QString>();
    offThread([ssid, password] {
        QString error;
        *password = WifiLink::savedPassword(ssid, &error);
        return error;
    }, [this, ssid, password](const QString &error) { emit savedPassword(ssid, *password, error); });
}

// An acknowledgement only means the message arrived. Stay on the setup network and see whether the
// light actually leaves it: two unanswered polls in a row mean it's switching networks.
void SetupSession::watchDeparture()
{
    Device *light = m_manager->find(m_serial);
    if (!light) {
        goHomeAndWait();
        return;
    }
    setState(State::Sending, tr("Watching for the light to leave its setup network…"));
    const Serial serial = light->serial();
    const Endpoint endpoint = light->endpoint();
    m_watchMisses = 0;
    QObject::disconnect(&m_watch, nullptr, this, nullptr);
    connect(&m_watch, &QTimer::timeout, this, [this, serial, endpoint] {
        LanClient::Request poll;
        poll.target = serial;
        poll.endpoint = endpoint;
        poll.type = +MessageType::LightGet;
        poll.timeoutMs = 1500;
        poll.retries = 0;
        poll.onReply = [this](const Packet &) { m_watchMisses = 0; };
        poll.onFailure = [this] {
            if (m_state != State::Sending || ++m_watchMisses < 2)
                return;
            m_watch.stop();
            m_deadline.stop();
            note(tr("It stopped answering on its setup network, so it's switching to “%1”.").arg(m_targetNetwork));
            goHomeAndWait();
        };
        m_client->send(std::move(poll));
    });
    m_watch.start(2000);

    QObject::disconnect(&m_deadline, nullptr, this, nullptr);
    connect(&m_deadline, &QTimer::timeout, this, [this] {
        if (m_state != State::Sending)
            return;
        m_watch.stop();
        const int seconds = (m_config ? m_config->value(Config::SetupLeaveTimeoutMs) : 30'000) / 1000;
        fail(tr("The light acknowledged the details for “%1” but was still on its setup network %2 s later, so it "
                "didn't act on them.").arg(m_targetNetwork).arg(seconds), true);
    });
    m_deadline.start(m_config ? m_config->value(Config::SetupLeaveTimeoutMs) : 30'000);
}

void SetupSession::goHomeAndWait()
{
    returnHome([this] {
        setState(State::Waiting, tr("Waiting for the light to join “%1”…").arg(m_targetNetwork));
        m_discovery->scanNow();
        m_rescan.start();
        QObject::disconnect(&m_deadline, nullptr, this, nullptr);
        connect(&m_deadline, &QTimer::timeout, this, [this] {
            if (m_state != State::Waiting)
                return;
            m_rescan.stop();
            fail(tr("The light left its setup network but didn't show up on “%1”. If it couldn't join (a wrong "
                    "password, say) it goes back to its setup network: scan Wi-Fi to check, and try again.")
                     .arg(m_targetNetwork), false);
        });
        m_deadline.start(m_config ? m_config->value(Config::SetupJoinTimeoutMs) : 120'000);
    });
}

void SetupSession::leave()
{
    if (m_state != State::Connected && m_state != State::Failed)
        return;
    returnHome([this] { setState(State::Idle, tr("Back on “%1”.").arg(m_homeNetwork)); });
}

void SetupSession::returnHome(std::function<void()> then)
{
    m_rescan.stop();
    m_deadline.stop();
    m_watch.stop();
    // The record from the setup network (its 172.16 address, default name, no room) is stale once
    // we leave; the light is read afresh when it turns up on your network.
    if (Device *light = m_manager->find(m_serial); light && light->endpoint().address == m_setupAddress)
        m_manager->forget(m_serial);
    const QString home = m_homeNetwork;
    // Rejoin directly when we have the password (the light was given the same network); otherwise
    // drop the light's network and let the system rejoin its preferred one.
    const QString password = m_targetNetwork == home ? m_targetPassword : QString();
    const int timeoutMs = m_config ? m_config->value(Config::SetupReturnTimeoutMs) : 45'000;
    setState(State::Returning, home.isEmpty() ? tr("Leaving the light's network…") : tr("Rejoining “%1”…").arg(home));

    offThread([home, password, timeoutMs] {
        QString error;
        if (!password.isEmpty() && WifiLink::join(home, password, &error))
            return QString();
        WifiLink::leave();
        if (home.isEmpty())
            return QString();
        for (int waited = 0; waited < timeoutMs; waited += 500) {
            if (WifiLink::currentNetwork() == home)
                return QString();
            QThread::msleep(500);
        }
        return error.isEmpty() ? QObject::tr("This computer didn't rejoin “%1” on its own.").arg(home) : error;
    }, [this, home, then](const QString &error) {
        if (!error.isEmpty()) {
            m_state = State::Failed;
            m_message = tr("%1 Join it from the Wi-Fi menu.").arg(error);
            note(m_message);
            emit changed();
            return;
        }
        note(tr("Back on “%1”.").arg(home.isEmpty() ? WifiLink::currentNetwork() : home));
        then();
    });
}

void SetupSession::finishSetup()
{
    if (!m_label.isEmpty())
        m_manager->setLabel(m_serial, m_label);
    if (!m_groupId.isEmpty())
        m_manager->setGroup(m_serial, m_groupId, m_groupLabel);
    m_targetPassword.clear();
    setState(State::Done, tr("Set up on “%1”.").arg(m_targetNetwork)
                              + (m_label.isEmpty() && m_groupId.isEmpty() ? QString() : tr(" Naming it and putting it in its room…")));
}

void SetupSession::fail(const QString &message, bool goHome)
{
    m_targetPassword.clear();
    if (goHome && !m_homeNetwork.isEmpty() && WifiLink::currentNetwork() != m_homeNetwork) {
        note(message);
        returnHome([this, message] { setState(State::Failed, message); });
        return;
    }
    m_rescan.stop();
    m_deadline.stop();
    setState(State::Failed, message);
}

void SetupSession::reset()
{
    if (busy())
        return;
    m_state = State::Idle;
    m_message.clear();
    emit changed();
}

} // namespace lumen
