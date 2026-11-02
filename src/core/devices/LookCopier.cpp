#include "LookCopier.h"

#include "Config.h"
#include "DeviceManager.h"

namespace lumen {

LookCopier::LookCopier(DeviceManager *manager, QObject *parent)
    : QObject(parent)
    , m_manager(manager)
{
    m_guard.setSingleShot(true);
    connect(&m_guard, &QTimer::timeout, this, [this] { finishCurrent(false); });
    connect(m_manager, &DeviceManager::requestSettled, this, &LookCopier::settled);
}

QString LookCopier::current() const
{
    if (!active())
        return {};
    const QString serial = m_targets.value(m_index);
    const Device *d = m_manager->find(serial);
    return d && !d->label().isEmpty() ? d->label() : serial;
}

void LookCopier::start(const QStringList &sources, const QStringList &targets, const QString &sourceName,
                       const QString &targetName)
{
    if (active())
        end(true);

    const Device *source = nullptr;
    for (const QString &serial : sources) {
        const Device *d = m_manager->find(serial);
        if (!d || !d->online())
            continue;
        const bool lit = d->targetPowered();
        if (!source || (lit && !source->targetPowered())
            || (lit == source->targetPowered() && d->targetHsbk().brightness > source->targetHsbk().brightness))
            source = d;
    }
    if (!source)
        return;
    m_color = source->targetHsbk();
    m_powered = source->targetPowered();

    m_targets.clear();
    for (const QString &serial : targets) {
        if (!sources.contains(serial) && !m_targets.contains(serial))
            m_targets << serial;
    }
    if (m_targets.isEmpty())
        return;
    m_sourceName = sourceName;
    m_targetName = targetName;
    m_done = 0;
    m_failed.clear();
    m_stopping = false;
    m_index = 0;
    next();
}

void LookCopier::stop()
{
    if (active())
        m_stopping = true;
    emit progressChanged();
}

void LookCopier::next()
{
    while (m_index < m_targets.size()) {
        if (m_stopping) {
            end(true);
            return;
        }
        const QString serial = m_targets.at(m_index);
        const Device *d = m_manager->find(serial);
        if (!d || !d->online()) {
            m_failed << (d && !d->label().isEmpty() ? d->label() : serial);
            ++m_index;
            continue;
        }
        m_outstanding = 2;
        m_currentFailed = false;
        emit progressChanged();
        // Colour first, instantly if the light is off so it never shows its old colour.
        m_manager->setColor(serial, m_color.hue / 65535.0 * 360.0, m_color.saturation / 65535.0,
                            m_color.brightness / 65535.0, m_color.kelvin, d->targetPowered() ? -1 : 0,
                            m_manager->reliable());
        m_manager->setPower(serial, m_powered, -1, m_manager->reliable());
        m_guard.start(m_manager->config()->value(Config::ReliableDeadlineMs) + 5000);
        return;
    }
    end(false);
}

void LookCopier::settled(Device *device, bool confirmed)
{
    if (!active() || m_outstanding == 0 || device->serialString() != m_targets.value(m_index))
        return;
    if (!confirmed)
        m_currentFailed = true;
    if (--m_outstanding == 0)
        finishCurrent(!m_currentFailed);
}

void LookCopier::finishCurrent(bool ok)
{
    if (!active())
        return;
    m_guard.stop();
    m_outstanding = 0;
    if (ok)
        ++m_done;
    else
        m_failed << current();
    ++m_index;
    next();
}

void LookCopier::end(bool stopped)
{
    m_guard.stop();
    m_index = -1;
    m_outstanding = 0;
    emit progressChanged();
    emit finished(m_done, int(m_failed.size()), stopped);
}

} // namespace lumen
