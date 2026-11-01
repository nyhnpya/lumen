#include "WifiScanner.h"

#import <CoreWLAN/CoreWLAN.h>

namespace lumen {

bool WifiScanner::platformSupported()
{
    return true;
}

std::optional<QList<WifiScanner::Network>> WifiScanner::scanBlocking(QString *error)
{
    @autoreleasepool {
        CWInterface *iface = [[CWWiFiClient sharedWiFiClient] interface];
        if (!iface) {
            *error = QObject::tr("This Mac has no Wi-Fi interface.");
            return std::nullopt;
        }
        if (!iface.powerOn) {
            *error = QObject::tr("Wi-Fi is turned off.");
            return std::nullopt;
        }

        NSError *scanError = nil;
        NSSet<CWNetwork *> *found = [iface scanForNetworksWithName:nil error:&scanError];
        if (!found) {
            *error = QObject::tr("Wi-Fi scan failed: %1")
                         .arg(QString::fromNSString(scanError.localizedDescription));
            return std::nullopt;
        }

        QList<WifiScanner::Network> networks;
        bool anyNamed = false;
        for (CWNetwork *n in found) {
            if (!n.ssid)
                continue;   // hidden network, or names withheld without Location permission
            anyNamed = true;
            networks.append({ QString::fromNSString(n.ssid), int(n.rssiValue) });
        }
        if (!anyNamed && found.count > 0) {
            *error = QObject::tr("macOS is hiding Wi-Fi network names. Allow Location for Lumen in System Settings "
                                 "› Privacy & Security › Location Services.");
            return std::nullopt;
        }
        return networks;
    }
}

} // namespace lumen
