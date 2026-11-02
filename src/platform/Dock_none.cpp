#include "Dock.h"

namespace lumen {

// Only macOS has a Dock to hide from.

bool Dock::supported()
{
    return false;
}

void Dock::apply(bool)
{
}

void Dock::activate()
{
}

} // namespace lumen
