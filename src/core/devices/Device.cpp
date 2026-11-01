#include "Device.h"

#include "lifx/Color.h"

#include <QCollator>

namespace lumen {

Device::Device(const lifx::Serial &serial, const lifx::Endpoint &endpoint, QObject *parent)
    : QObject(parent)
    , m_serial(serial)
    , m_endpoint(endpoint)
    , m_lastSeen(QDateTime::currentDateTime())
{
}

QString Device::color() const
{
    return lifx::displayColor(m_color);
}

int compareNames(const QString &a, const QString &b)
{
    static const QCollator collator = [] {
        QCollator c;
        c.setNumericMode(true);
        c.setCaseSensitivity(Qt::CaseInsensitive);
        return c;
    }();
    return collator.compare(a, b);
}

} // namespace lumen
