#include "WifiScanner.h"

namespace lumen {

// Windows (WLAN API), Linux (NetworkManager) and Android (WifiManager) can scan and are still to do.
// iOS doesn't let apps scan for Wi-Fi networks at all.

bool WifiScanner::platformSupported()
{
    return false;
}

std::optional<QList<WifiScanner::Network>> WifiScanner::scanBlocking(QString *error)
{
    *error = QObject::tr("Scanning for Wi-Fi networks isn't supported on this platform yet.");
    return std::nullopt;
}

} // namespace lumen
