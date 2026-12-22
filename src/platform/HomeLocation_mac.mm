#include "HomeLocation.h"

#import <CoreLocation/CoreLocation.h>
#include <TargetConditionals.h>
#import <Foundation/Foundation.h>
#if TARGET_OS_IOS
#import <UIKit/UIKit.h>
#endif

// CoreLocation for this Mac's location, CLGeocoder for names: both answer on the main thread.

@interface LumenLocationDelegate : NSObject <CLLocationManagerDelegate>
@property(nonatomic, assign) lumen::HomeLocation *owner;
@property(nonatomic, strong) CLLocationManager *manager;
@property(nonatomic, strong) CLGeocoder *geocoder;
@property(nonatomic, assign) BOOL wanted;   // a locate() is waiting for permission or a fix
@end

namespace {

QString labelOf(CLPlacemark *p)
{
    // "Chicago, IL"; falling back to whatever the placemark has.
    NSMutableArray<NSString *> *parts = [NSMutableArray array];
    if (p.locality.length > 0)
        [parts addObject:p.locality];
    if (p.administrativeArea.length > 0)
        [parts addObject:p.administrativeArea];
    if (parts.count == 0 && p.name.length > 0)
        [parts addObject:p.name];
    if (parts.count == 0 && p.country.length > 0)
        [parts addObject:p.country];
    return QString::fromNSString([parts componentsJoinedByString:@", "]);
}

void reportPlacemark(lumen::HomeLocation *owner, CLLocation *location, CLPlacemark *placemark)
{
    owner->report(location.coordinate.latitude, location.coordinate.longitude,
                  placemark.timeZone ? QString::fromNSString(placemark.timeZone.name) : QString(),
                  placemark ? labelOf(placemark) : QString());
}

} // namespace

@implementation LumenLocationDelegate

- (void)describe:(CLLocation *)location
{
    // Name the place (and find its time zone); the coordinates stand even if that fails.
    [self.geocoder reverseGeocodeLocation:location
                        completionHandler:^(NSArray<CLPlacemark *> *placemarks, NSError *) {
                            reportPlacemark(self.owner, location, placemarks.firstObject);
                        }];
}

- (void)locationManagerDidChangeAuthorization:(CLLocationManager *)manager
{
    if (!self.wanted)
        return;
    const CLAuthorizationStatus status = manager.authorizationStatus;
#if TARGET_OS_IOS
    const bool allowed = status == kCLAuthorizationStatusAuthorizedAlways || status == kCLAuthorizationStatusAuthorizedWhenInUse;
#else
    const bool allowed = status == kCLAuthorizationStatusAuthorizedAlways;   // macOS grants "when in use" as this
#endif
    if (allowed)
        [manager requestLocation];
    else if (status == kCLAuthorizationStatusDenied || status == kCLAuthorizationStatusRestricted) {
        self.wanted = NO;
#if TARGET_OS_IOS
        // "iPhone" or "iPad"
        const QString device = QString::fromNSString([UIDevice currentDevice].model);
        self.owner->fail(QStringLiteral("Lumen isn't allowed to see this %1's location. Turn it on in Settings › "
                                        "Privacy & Security › Location Services, or type a city or ZIP.")
                             .arg(device));
#else
        self.owner->fail(QStringLiteral("Lumen isn't allowed to see this Mac's location. Turn it on in System "
                                        "Settings › Privacy & Security › Location Services, or type a city or ZIP."));
#endif
    }
}

- (void)locationManager:(CLLocationManager *)manager didUpdateLocations:(NSArray<CLLocation *> *)locations
{
    (void)manager;
    if (!self.wanted || locations.count == 0)
        return;
    self.wanted = NO;
    [self describe:locations.lastObject];
}

- (void)locationManager:(CLLocationManager *)manager didFailWithError:(NSError *)error
{
    (void)manager;
    if (!self.wanted)
        return;
    self.wanted = NO;
    self.owner->fail(QStringLiteral("Couldn't find this Mac's location: %1").arg(QString::fromNSString(error.localizedDescription)));
}

@end

namespace lumen {

struct HomeLocation::Native
{
    LumenLocationDelegate *delegate = nil;
};

HomeLocation::HomeLocation(QObject *parent)
    : QObject(parent)
    , m_native(new Native)
{
    m_native->delegate = [[LumenLocationDelegate alloc] init];
    m_native->delegate.owner = this;
    m_native->delegate.geocoder = [[CLGeocoder alloc] init];
}

HomeLocation::~HomeLocation()
{
    m_native->delegate.manager.delegate = nil;
    m_native->delegate.owner = nullptr;
    delete m_native;
}

bool HomeLocation::supported() const
{
    return true;
}

void HomeLocation::locate()
{
    LumenLocationDelegate *d = m_native->delegate;
    start();
    if (!d.manager) {
        d.manager = [[CLLocationManager alloc] init];
        d.manager.delegate = d;
        d.manager.desiredAccuracy = kCLLocationAccuracyKilometer;   // a town is plenty for the sun
    }
    d.wanted = YES;
    if (d.manager.authorizationStatus == kCLAuthorizationStatusNotDetermined)
        [d.manager requestWhenInUseAuthorization];   // answers in locationManagerDidChangeAuthorization
    else
        [d locationManagerDidChangeAuthorization:d.manager];
}

void HomeLocation::lookUp(const QString &place)
{
    const QString trimmed = place.trimmed();
    if (trimmed.isEmpty())
        return;
    start();
    [m_native->delegate.geocoder geocodeAddressString:trimmed.toNSString()
                                    completionHandler:^(NSArray<CLPlacemark *> *placemarks, NSError *error) {
                                        CLPlacemark *p = placemarks.firstObject;
                                        if (!p || !p.location)
                                            fail(error ? QStringLiteral("Couldn't find \"%1\".").arg(trimmed)
                                                       : QStringLiteral("Nothing called \"%1\".").arg(trimmed));
                                        else
                                            reportPlacemark(this, p.location, p);
                                    }];
}

} // namespace lumen
