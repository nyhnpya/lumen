#include "WifiLink.h"

#include <QObject>

namespace lumen {

// Windows (WLAN API), Linux (NetworkManager) and Android (WifiNetworkSpecifier) are still to do.
// iOS only allows joining through NEHotspotConfiguration, which asks the user each time.

bool WifiLink::supported()
{
    return false;
}

QString WifiLink::currentNetwork()
{
    return {};
}

bool WifiLink::join(const QString &, const QString &, QString *error)
{
    *error = QObject::tr("Switching Wi-Fi networks isn't supported on this platform yet.");
    return false;
}

QList<WifiLink::Nearby> WifiLink::nearby(QString *error)
{
    *error = QObject::tr("Scanning for Wi-Fi networks isn't supported on this platform yet.");
    return {};
}

void WifiLink::leave()
{
}

QString WifiLink::savedPassword(const QString &, QString *error)
{
    *error = QObject::tr("Reading saved Wi-Fi passwords isn't supported on this platform yet.");
    return {};
}

bool WifiLink::find(const QString &, bool *, QString *error)
{
    *error = QObject::tr("Scanning for Wi-Fi networks isn't supported on this platform yet.");
    return false;
}

} // namespace lumen
