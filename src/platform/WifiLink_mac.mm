#include "WifiLink.h"

#include <QObject>

#import <CoreWLAN/CoreWLAN.h>

namespace lumen {

namespace {

CWInterface *wifiInterface(QString *error)
{
    CWInterface *iface = [[CWWiFiClient sharedWiFiClient] interface];
    if (!iface && error)
        *error = QObject::tr("This Mac has no Wi-Fi interface.");
    return iface;
}

CWNetwork *scanFor(CWInterface *iface, const QString &ssid, QString *error)
{
    NSError *scanError = nil;
    NSSet<CWNetwork *> *found = [iface scanForNetworksWithName:ssid.toNSString() error:&scanError];
    if (!found) {
        *error = QObject::tr("Wi-Fi scan failed: %1").arg(QString::fromNSString(scanError.localizedDescription));
        return nil;
    }
    // Strongest first, in case several access points share the name.
    CWNetwork *best = nil;
    for (CWNetwork *n in found) {
        if (!best || n.rssiValue > best.rssiValue)
            best = n;
    }
    if (!best)
        *error = QObject::tr("“%1” isn't in range.").arg(ssid);
    return best;
}

} // namespace

bool WifiLink::supported()
{
    return true;
}

QString WifiLink::currentNetwork()
{
    @autoreleasepool {
        CWInterface *iface = wifiInterface(nullptr);
        return iface && iface.ssid ? QString::fromNSString(iface.ssid) : QString();
    }
}

void WifiLink::leave()
{
    @autoreleasepool {
        if (CWInterface *iface = wifiInterface(nullptr))
            [iface disassociate];
    }
}

bool WifiLink::find(const QString &ssid, bool *secured, QString *error)
{
    @autoreleasepool {
        CWInterface *iface = wifiInterface(error);
        if (!iface)
            return false;
        CWNetwork *network = scanFor(iface, ssid, error);
        if (!network)
            return false;
        *secured = ![network supportsSecurity:kCWSecurityNone];
        return true;
    }
}

bool WifiLink::join(const QString &ssid, const QString &password, QString *error)
{
    @autoreleasepool {
        CWInterface *iface = wifiInterface(error);
        if (!iface)
            return false;
        if (!iface.powerOn) {
            *error = QObject::tr("Wi-Fi is turned off.");
            return false;
        }
        CWNetwork *network = scanFor(iface, ssid, error);
        if (!network)
            return false;
        NSError *joinError = nil;
        if (![iface associateToNetwork:network password:password.isEmpty() ? nil : password.toNSString() error:&joinError]) {
            *error = QObject::tr("Couldn't join “%1”: %2").arg(ssid, QString::fromNSString(joinError.localizedDescription));
            return false;
        }
        return true;
    }
}

} // namespace lumen
