#include "Color.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace lumen::lifx {

namespace {

using Rgb = std::array<double, 3>;

double clamp255(double v) { return std::clamp(v, 0.0, 255.0); }

// Tanner Helland's blackbody approximation, good enough for 1000-40000K.
Rgb kelvinToRgb(double kelvin)
{
    const double t = kelvin / 100.0;
    double r, g, b;
    if (t <= 66) {
        r = 255;
        g = 99.4708025861 * std::log(t) - 161.1195681661;
        b = t <= 19 ? 0 : 138.5177312231 * std::log(t - 10) - 305.0447927307;
    } else {
        r = 329.698727446 * std::pow(t - 60, -0.1332047592);
        g = 288.1221695283 * std::pow(t - 60, -0.0755148492);
        b = 255;
    }
    return { clamp255(r), clamp255(g), clamp255(b) };
}

Rgb hueToRgb(double degrees)
{
    auto f = [degrees](double n) {
        const double k = std::fmod(n + degrees / 60.0, 6.0);
        return 255.0 * (1.0 - std::max(0.0, std::min({ k, 4.0 - k, 1.0 })));
    };
    return { f(5), f(3), f(1) };
}

} // namespace

QString displayColor(const Hsbk &color)
{
    const double s = color.saturation / 65535.0;
    const Rgb white = kelvinToRgb(color.kelvin ? color.kelvin : 3500);
    const Rgb hue = hueToRgb(color.hue / 65535.0 * 360.0);

    QString out = QStringLiteral("#");
    for (int i = 0; i < 3; ++i) {
        const int v = static_cast<int>(std::lround(white[i] * (1 - s) + hue[i] * s));
        out += QStringLiteral("%1").arg(v, 2, 16, QLatin1Char('0'));
    }
    return out;
}

} // namespace lumen::lifx
