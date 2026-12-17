#pragma once

#include <QDateTime>
#include <QObject>
#include <QTimer>
#include <QVariantList>

#include <optional>

namespace lumen {

class Config;
class DeviceManager;

// Finds LIFX lights that aren't on any network yet. A new or reset LIFX light broadcasts its own
// Wi-Fi network (a "setup network") named after its product and the end of its MAC address; this
// scans for those. Scanning is per platform: macOS uses CoreWLAN and needs Location permission to
// see network names; Linux asks NetworkManager; iOS doesn't let apps scan at all; others are not
// supported yet.
class WifiScanner : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool supported READ supported CONSTANT)
    Q_PROPERTY(bool scanning READ scanning NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QDateTime lastScan READ lastScan NOTIFY changed)
    // Setup networks seen in the last scan: { ssid, product, macSuffix, rssi, knownSerial, knownLabel }.
    // knownSerial is set when the network belongs to a light Lumen already knows, which means that
    // light has lost its Wi-Fi settings.
    Q_PROPERTY(QVariantList setupNetworks READ setupNetworks NOTIFY changed)

public:
    struct Network
    {
        QString ssid;
        int rssi = 0;
    };

    struct SetupNetwork
    {
        QString product;     // e.g. "LIFX Color A19", as far as the name says
        QString macSuffix;   // last 6 hex digits of the light's MAC, lower case
    };

    WifiScanner(DeviceManager *devices, const Config *config, QObject *parent = nullptr);

    bool supported() const;
    bool scanning() const { return m_scanning; }
    QString error() const { return m_error; }
    QDateTime lastScan() const { return m_lastScan; }
    QVariantList setupNetworks() const { return m_setupNetworks; }

    Q_INVOKABLE void scan();

    // Whether an SSID is a LIFX light's setup network, and what it says about the light.
    static std::optional<SetupNetwork> parseSetupNetwork(const QString &ssid);
    // Whether a setup network's MAC suffix belongs to the light with this serial.
    static bool matchesSerial(const QString &macSuffix, const QString &serial);

signals:
    void changed();

private:
    void applyConfig();
    void startScan();
    void finish(const QList<Network> &networks, const QString &error);
    QVariantList describe(const QList<Network> &networks) const;

    // Platform back end. Blocks for a few seconds; runs on a worker thread. Returns nullopt with
    // `error` set when it can't scan.
    static std::optional<QList<Network>> scanBlocking(QString *error);
    static bool platformSupported();

    DeviceManager *m_devices;
    const Config *m_config;
    QTimer m_timer;
    bool m_scanning = false;
    QString m_error;
    QDateTime m_lastScan;
    QVariantList m_setupNetworks;
};

} // namespace lumen
