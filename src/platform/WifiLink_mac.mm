#include "WifiLink.h"

#include <QObject>

#import <CoreWLAN/CoreWLAN.h>

// CoreWLANUtil.h declares this without extern "C", so from Objective-C++ it would link against a
// mangled name that doesn't exist. Bind a C declaration to the real symbol instead.
extern "C" OSStatus lumenFindWiFiPassword(CWKeychainDomain domain, NSData *ssid, NSString *__nullable *__nullable password)
    __asm__("_CWKeychainFindWiFiPassword");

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

QList<WifiLink::Nearby> WifiLink::nearby(QString *error)
{
    @autoreleasepool {
        CWInterface *iface = wifiInterface(error);
        if (!iface)
            return {};
        NSError *scanError = nil;
        NSSet<CWNetwork *> *found = [iface scanForNetworksWithName:nil error:&scanError];
        if (!found) {
            *error = QObject::tr("Wi-Fi scan failed: %1").arg(QString::fromNSString(scanError.localizedDescription));
            return {};
        }
        QList<Nearby> out;
        for (CWNetwork *n in found) {
            if (!n.ssid)
                continue;
            const QString ssid = QString::fromNSString(n.ssid);
            auto it = std::find_if(out.begin(), out.end(), [&](const Nearby &x) { return x.ssid == ssid; });
            if (it == out.end()) {
                out.append({ ssid, int(n.rssiValue) });
                it = out.end() - 1;
            }
            it->rssi = qMax(it->rssi, int(n.rssiValue));
            const CWChannelBand band = n.wlanChannel.channelBand;
            it->band24 |= band == kCWChannelBand2GHz;
            it->band5 |= band == kCWChannelBand5GHz || band == kCWChannelBand6GHz;
            it->open |= [n supportsSecurity:kCWSecurityNone];
            it->wpa |= [n supportsSecurity:kCWSecurityWPAPersonal];
            it->wpaMixed |= [n supportsSecurity:kCWSecurityWPAPersonalMixed];
            it->wpa2 |= [n supportsSecurity:kCWSecurityWPA2Personal] || [n supportsSecurity:kCWSecurityWPA3Transition];
            it->wpa3Only |= [n supportsSecurity:kCWSecurityWPA3Personal] && ![n supportsSecurity:kCWSecurityWPA3Transition];
        }
        std::sort(out.begin(), out.end(), [](const Nearby &a, const Nearby &b) { return a.rssi > b.rssi; });
        return out;
    }
}

void WifiLink::leave()
{
    @autoreleasepool {
        if (CWInterface *iface = wifiInterface(nullptr))
            [iface disassociate];
    }
}

QString WifiLink::savedPassword(const QString &ssid, QString *error)
{
    @autoreleasepool {
        NSString *password = nil;
        const QByteArray name = ssid.toUtf8();
        NSData *ssidData = [NSData dataWithBytes:name.constData() length:NSUInteger(name.size())];
        const OSStatus status = lumenFindWiFiPassword(kCWKeychainDomainSystem, ssidData, &password);
        if (status == errSecSuccess && password)
            return QString::fromNSString(password);
        if (status == errSecItemNotFound)
            *error = QObject::tr("This Mac has no saved password for “%1”.").arg(ssid);
        else if (status == errSecUserCanceled || status == errSecAuthFailed)
            *error = QObject::tr("macOS didn't allow reading the saved password.");
        else
            *error = QObject::tr("Couldn't read the saved password (error %1).").arg(status);
        return {};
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
