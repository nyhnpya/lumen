#include "HomeLocation.h"

#include <QTimeZone>

namespace lumen {

void HomeLocation::start()
{
    m_busy = true;
    m_error.clear();
    emit changed();
}

void HomeLocation::report(double latitude, double longitude, const QString &timeZone, const QString &label)
{
    m_busy = false;
    m_error.clear();
    emit changed();
    // A place without a time zone of its own gets this Mac's.
    emit found(latitude, longitude, timeZone.isEmpty() ? QString::fromLatin1(QTimeZone::systemTimeZoneId()) : timeZone,
               label);
}

void HomeLocation::fail(const QString &error)
{
    m_busy = false;
    m_error = error;
    emit changed();
}

} // namespace lumen
