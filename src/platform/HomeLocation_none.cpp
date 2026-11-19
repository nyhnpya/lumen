#include "HomeLocation.h"

// No location back end on this platform: a city or ZIP can't be looked up either.
namespace lumen {

struct HomeLocation::Native
{
};

HomeLocation::HomeLocation(QObject *parent)
    : QObject(parent)
{
}

HomeLocation::~HomeLocation() = default;

bool HomeLocation::supported() const
{
    return false;
}

void HomeLocation::locate()
{
    fail(QStringLiteral("Finding the location isn't supported here."));
}

void HomeLocation::lookUp(const QString &)
{
    fail(QStringLiteral("Looking up places isn't supported here."));
}

} // namespace lumen
