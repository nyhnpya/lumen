#pragma once

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QTimer>

class QNetworkAccessManager;

namespace lumen {

class Config;

// Reads an AT&T gateway's Device List page (no login needed on BGW-series gateways) to learn how
// each light reaches the network: which of the gateway's Wi-Fi networks and band, or which Ethernet
// port. The gateway can't see past its own ports, so lights behind a mesh or access point show as
// that port; give ports names (e.g. "LivingRoom (Deco)") to make those readable.
class AttGateway : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString address READ address WRITE setAddress NOTIFY settingsChanged)
    Q_PROPERTY(bool reading READ reading NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QDateTime lastRead READ lastRead NOTIFY changed)
    Q_PROPERTY(QStringList ports READ ports NOTIFY changed)   // Ethernet ports that have LIFX lights behind them
    Q_PROPERTY(int revision READ revision NOTIFY changed)     // bumps on every change; bind to it in QML

public:
    struct Connection
    {
        enum class Kind { Unknown, WiFi, Ethernet };
        Kind kind = Kind::Unknown;
        QString network;   // Wi-Fi network name
        QString band;      // "2.4 GHz", "5 GHz"
        QString port;      // "LAN-4"
        QString raw;       // as the gateway wrote it
    };

    struct Client
    {
        QString mac;       // lower case, colon separated, as the gateway lists it
        QString ip;
        QString name;
        bool active = false;
        Connection connection;
    };

    // `persistent`: keep the address and port names in QSettings. Tests use non-persistent instances.
    AttGateway(const Config *config, bool persistent = false, QObject *parent = nullptr);

    QString address() const { return m_address; }
    void setAddress(const QString &address);
    bool reading() const { return m_reading; }
    QString error() const { return m_error; }
    QDateTime lastRead() const { return m_lastRead; }
    QStringList ports() const;
    int revision() const { return m_revision; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE QString portName(const QString &port) const { return m_portNames.value(port); }
    Q_INVOKABLE void setPortName(const QString &port, const QString &name);

    // How a device with this IP and LIFX serial is connected, in words; empty when the gateway
    // doesn't list it. Matches by IP, then by MAC (some LIFX models use serial + 1 as their Wi-Fi MAC).
    Q_INVOKABLE QString describe(const QString &ip, const QString &serial) const;
    const Client *find(const QString &ip, const QString &serial) const;

    // Parses the Device List page. Every device is returned; callers pick the ones they know.
    static QList<Client> parseDeviceList(const QString &html);
    static Connection parseConnection(const QString &text);

    // For tests: use this HTML as if the gateway had returned it.
    void load(const QString &html);

signals:
    void changed();
    void settingsChanged();

private:
    void applyConfig();

    const Config *m_config;
    bool m_persistent;
    QNetworkAccessManager *m_network;
    QTimer m_timer;
    QString m_address;
    QHash<QString, QString> m_portNames;
    QList<Client> m_clients;
    bool m_reading = false;
    QString m_error;
    QDateTime m_lastRead;
    int m_revision = 0;
};

} // namespace lumen
