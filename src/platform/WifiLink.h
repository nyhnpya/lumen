#pragma once

#include <QList>
#include <QString>

namespace lumen {

// This computer's Wi-Fi connection: which network it's on, and switching networks. Every call
// blocks (a join takes seconds), so call from a worker thread. macOS needs Location permission
// for network names; other platforms are not supported yet.
class WifiLink
{
public:
    // A network in range, merged across its access points (a mesh shows up many times).
    struct Nearby
    {
        QString ssid;
        int rssi = 0;           // strongest access point
        bool band24 = false, band5 = false;
        bool open = false, wpa = false, wpaMixed = false, wpa2 = false, wpa3Only = false;
    };
    // Networks in range, strongest first. Empty with `error` set on failure.
    static QList<Nearby> nearby(QString *error);

    static bool supported();
    // The network this computer is on, or empty if none (or the name is withheld).
    static QString currentNetwork();
    // Joins `ssid`; an empty password for open networks. False with `error` set on failure.
    static bool join(const QString &ssid, const QString &password, QString *error);
    // Drops the current network; the system then rejoins its preferred network on its own.
    static void leave();
    // The password this computer saved for `ssid`. macOS asks for an administrator's approval each
    // time. Empty with `error` set if it's declined or there is none.
    static QString savedPassword(const QString &ssid, QString *error);
    // Whether `ssid` is in range and needs a password, from a fresh scan. False if not found.
    static bool find(const QString &ssid, bool *secured, QString *error);
};

} // namespace lumen
