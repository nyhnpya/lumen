#pragma once

#include <QElapsedTimer>
#include <QObject>

namespace lumen {

// Someone using Lumen: every touch, click, key, scroll or pointer move anywhere in the app, popups
// included, seen before any item gets it. The shell uses it to go back to Home when no one has for
// a while. Also closes what's open (popups, the drawer), which QML can't list for itself.
class Activity : public QObject
{
    Q_OBJECT

public:
    explicit Activity(QObject *parent = nullptr);

    // Popups (Popup, Drawer, a combo box's list) under @p root that are open now, besides @p except.
    Q_INVOKABLE int openPopups(QObject *root, QObject *except = nullptr) const;
    // Closes every open popup under @p root.
    Q_INVOKABLE void closePopups(QObject *root) const;

signals:
    // At most a few times a second while someone is using the app.
    void active();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QElapsedTimer m_last;
};

} // namespace lumen
