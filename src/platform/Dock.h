#pragma once

#include <QObject>

namespace lumen {

// Whether Lumen shows in the macOS Dock (and the app switcher), or runs from the menu bar alone.
// Remembered between launches. Other platforms have no Dock: `supported` is false and `shown`
// stays true.
class Dock : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool supported READ supported CONSTANT)
    Q_PROPERTY(bool shown READ shown WRITE setShown NOTIFY shownChanged)

public:
    explicit Dock(QObject *parent = nullptr);

    static bool supported();
    bool shown() const { return m_shown; }
    void setShown(bool shown);

    // Brings Lumen to the front; needed when it has no Dock icon to be activated through.
    Q_INVOKABLE static void activate();

signals:
    void shownChanged();

private:
    static void apply(bool shown);

    bool m_shown = true;
};

} // namespace lumen
