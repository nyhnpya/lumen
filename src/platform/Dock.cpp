#include "Dock.h"

#include <QSettings>

namespace lumen {

namespace {
const QString kKey = QStringLiteral("ui/showInDock");
}

Dock::Dock(QObject *parent)
    : QObject(parent)
    , m_shown(!supported() || QSettings().value(kKey, true).toBool())
{
    if (!m_shown)
        apply(false);
}

void Dock::setShown(bool shown)
{
    if (!supported() || shown == m_shown)
        return;
    m_shown = shown;
    QSettings().setValue(kKey, shown);
    apply(shown);
    emit shownChanged();
}

} // namespace lumen
