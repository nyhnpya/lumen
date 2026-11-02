#pragma once

// Shared by the macOS Wi-Fi back ends (Objective-C++ only).

#import <CoreWLAN/CoreWLAN.h>
#import <Foundation/Foundation.h>

namespace lumen {

// CoreWLAN refuses a scan while another is running (ours, or macOS's own) with "Resource busy".
// Wait and try again a few times before reporting the error. Blocks; call off the UI thread.
inline NSSet<CWNetwork *> *scanWithRetry(CWInterface *iface, NSString *name, NSError **error)
{
    constexpr int kAttempts = 6;
    for (int attempt = 1;; ++attempt) {
        NSError *scanError = nil;
        NSSet<CWNetwork *> *found = [iface scanForNetworksWithName:name error:&scanError];
        if (found || attempt == kAttempts) {
            if (error)
                *error = scanError;
            return found;
        }
        [NSThread sleepForTimeInterval:1.0];
    }
}

} // namespace lumen
