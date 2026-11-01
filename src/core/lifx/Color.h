#pragma once

#include "Messages.h"

#include <QString>

namespace lumen::lifx {

// Approximate on-screen colour for a bulb state, as "#rrggbb". Saturation blends between the
// white point (from kelvin) and the pure hue. Brightness is deliberately ignored: the UI
// expresses brightness as glow intensity, not as a darker colour.
QString displayColor(const Hsbk &color);

} // namespace lumen::lifx
