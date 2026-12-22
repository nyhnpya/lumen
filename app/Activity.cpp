#include "Activity.h"

#include <QCoreApplication>
#include <QEvent>
#include <QVariant>

namespace lumen {

namespace {

constexpr qint64 kThrottleMs = 250;

bool isInput(QEvent::Type type)
{
    switch (type) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::MouseMove:
    case QEvent::Wheel:
    case QEvent::KeyPress:
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
    case QEvent::TabletPress:
    case QEvent::NativeGesture:
        return true;
    default:
        return false;
    }
}

// Every open popup under root: Qt Quick Controls' popups are QObject children of the item they're
// declared in (or created for), so a search from the window finds them all.
QList<QObject *> popupsUnder(QObject *root)
{
    QList<QObject *> open;
    if (!root)
        return open;
    const QList<QObject *> all = root->findChildren<QObject *>();
    for (QObject *o : all) {
        if (o->inherits("QQuickPopup") && o->property("opened").toBool())
            open.append(o);
    }
    return open;
}

} // namespace

Activity::Activity(QObject *parent)
    : QObject(parent)
{
    // On the application, so it sees input bound for every window and popup.
    QCoreApplication::instance()->installEventFilter(this);
}

int Activity::openPopups(QObject *root, QObject *except) const
{
    const QList<QObject *> open = popupsUnder(root);
    return int(open.size()) - (open.contains(except) ? 1 : 0);
}

void Activity::closePopups(QObject *root) const
{
    for (QObject *popup : popupsUnder(root))
        QMetaObject::invokeMethod(popup, "close");
}

bool Activity::eventFilter(QObject *watched, QEvent *event)
{
    // Every input event passes through for each object in its way; one signal per burst is plenty.
    if (isInput(event->type()) && (!m_last.isValid() || m_last.elapsed() >= kThrottleMs)) {
        m_last.start();
        emit active();
    }
    return QObject::eventFilter(watched, event);
}

} // namespace lumen
