#include "Device.h"

#include "lifx/Color.h"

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

} // namespace lumen
