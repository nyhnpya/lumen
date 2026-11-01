#pragma once

#include "lifx/Packet.h"

#include <QHostAddress>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>

#include <functional>

class QSslSocket;

namespace lumen {

class Config;
class Device;
class DeviceManager;
namespace lifx {
class Discovery;
class LanClient;
struct Endpoint;
}

// Works with a LIFX light that isn't on any network yet, through its own setup Wi-Fi network:
// switch this computer onto it, find the light (so it can be blinked and switched like any
// other), send it the details of your Wi-Fi, switch back, and wait for the light to turn up.
// One light at a time. Every step is logged; failures always end with this computer back on the
// network it started on (or say clearly that it isn't).
class SetupSession : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY changed)            // see State
    Q_PROPERTY(bool busy READ busy NOTIFY changed)                 // a step is running
    Q_PROPERTY(QString setupNetwork READ setupNetwork NOTIFY changed)
    Q_PROPERTY(QString homeNetwork READ homeNetwork NOTIFY changed)
    Q_PROPERTY(QObject *device READ device NOTIFY changed)         // the light, once found
    Q_PROPERTY(QString message READ message NOTIFY changed)        // what's happening, or what went wrong
    Q_PROPERTY(QStringList log READ log NOTIFY changed)
    Q_PROPERTY(QString logText READ logText NOTIFY changed)        // the log as one block of text
    Q_PROPERTY(QString logFile READ logFile CONSTANT)              // every session is also appended here
    // Networks the light could join: { ssid, rssi, bands, security (lifx::WifiSecurity to use, 0 if
    // the light can't), problem (why it can't, or "") }. Refreshed when the light is found.
    Q_PROPERTY(QVariantList networks READ networks NOTIFY networksChanged)
    Q_PROPERTY(bool scanningNetworks READ scanningNetworks NOTIFY networksChanged)

public:
    // idle → joining → finding → connected → sending → returning → waiting → done
    // Any step can end in "failed"; leave() goes connected → returning → idle.
    enum class State { Idle, Joining, Finding, Connected, Sending, Returning, Waiting, Done, Failed };

    SetupSession(DeviceManager *manager, lifx::Discovery *discovery, lifx::LanClient *client, const Config *config,
                 QObject *parent = nullptr);

    QString state() const;
    bool busy() const;
    QString setupNetwork() const { return m_setupNetwork; }
    QString homeNetwork() const { return m_homeNetwork; }
    QObject *device() const;
    QString message() const { return m_message; }
    QStringList log() const { return m_log; }
    QString logText() const { return m_log.join(QLatin1Char('\n')); }
    QString logFile() const;
    QVariantList networks() const { return m_networks; }
    bool scanningNetworks() const { return m_scanningNetworks; }
    Q_INVOKABLE void scanNetworks();

    // The network this computer is on now, for display.
    Q_INVOKABLE QString currentNetwork() const;
    // Whether a network in range needs a password; false if it can't tell.
    Q_INVOKABLE bool isSecured(const QString &ssid) const;

    Q_INVOKABLE void connectTo(const QString &setupNetwork);
    // Sends the light your Wi-Fi details. `security` is lifx::WifiSecurity. Once the light is on
    // your network, `label` and the room (`groupId`, `groupLabel`) are applied if given.
    Q_INVOKABLE void sendWifi(const QString &ssid, const QString &password, int security, const QString &label,
                              const QString &groupId, const QString &groupLabel);
    // Asks the system for this computer's saved password for `ssid` (macOS asks for approval);
    // answers with savedPassword().
    Q_INVOKABLE void fetchSavedPassword(const QString &ssid);
    // Leaves the light's network without setting it up.
    Q_INVOKABLE void leave();
    // Back to idle after done or failed.
    Q_INVOKABLE void reset();

signals:
    void changed();
    void savedPassword(const QString &ssid, const QString &password, const QString &error);
    void networksChanged();

private:
    void setState(State state, const QString &message);
    void note(const QString &line);
    void fail(const QString &message, bool goHome);
    void returnHome(std::function<void()> then);
    void onDeviceSeen(const lifx::Serial &serial, const lifx::Endpoint &endpoint);
    bool concernsLight(const lifx::Serial &target) const;
    void finishSetup();
    void watchDeparture();
    // SetAccessPoint only counts over TLS to the light (port 56700); over UDP it's acknowledged
    // and ignored. Tries TLS 1.2+, then legacy TLS 1.0 for older firmware.
    void sendOverTls(const QByteArray &message, bool legacy);
    void goHomeAndWait();
    // Runs `work` on a worker thread and `done` back on this thread, unless this object is gone.
    void offThread(std::function<QString()> work, std::function<void(const QString &error)> done);

    DeviceManager *m_manager;
    lifx::Discovery *m_discovery;
    lifx::LanClient *m_client;
    const Config *m_config;

    State m_state = State::Idle;
    QString m_setupNetwork, m_homeNetwork, m_message;
    QString m_suffix;                 // MAC suffix from the setup network name
    QString m_serial;                 // the light, once found
    QHostAddress m_setupAddress;      // where it answered on its setup network
    QString m_targetNetwork, m_targetPassword;
    QString m_label, m_groupId, m_groupLabel;
    QStringList m_log;
    QVariantList m_networks;
    bool m_scanningNetworks = false;
    QTimer m_rescan;                  // GetService while looking for the light
    QTimer m_deadline;
    QSslSocket *m_tls = nullptr;
    QByteArray m_tlsReceived;
    bool m_tlsSent = false;
    QTimer m_tlsTimer;
    QTimer m_watch;                   // LightGet on the setup network while waiting for the light to leave
    int m_watchMisses = 0;
};

} // namespace lumen
