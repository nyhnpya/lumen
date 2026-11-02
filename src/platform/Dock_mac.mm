#include "Dock.h"

#import <AppKit/AppKit.h>

namespace lumen {

bool Dock::supported()
{
    return true;
}

void Dock::apply(bool shown)
{
    // Accessory: no Dock icon and no app switcher entry, but windows still work.
    [NSApp setActivationPolicy:shown ? NSApplicationActivationPolicyRegular : NSApplicationActivationPolicyAccessory];
    // Changing the policy sends Lumen to the back; keep it where the user is looking.
    activate();
}

void Dock::activate()
{
    [NSApp activateIgnoringOtherApps:YES];
}

} // namespace lumen
