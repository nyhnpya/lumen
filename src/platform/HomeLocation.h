#pragma once

#include <QObject>
#include <QString>

namespace lumen {

// Where the home is, for Lumen Hub's sunrise and sunset schedules: this Mac's location (once, when
// asked), or a city or ZIP code looked up by macOS. The answer goes to the hub and nowhere else.
// Without a back end (not macOS), `supported` is false.
class HomeLocation : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool supported READ supported CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit HomeLocation(QObject *parent = nullptr);
    ~HomeLocation() override;

    bool supported() const;
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }

    // This Mac's location; asks for permission the first time.
    Q_INVOKABLE void locate();
    // A city, address or ZIP code.
    Q_INVOKABLE void lookUp(const QString &place);

    // Back ends report here (on the main thread).
    void report(double latitude, double longitude, const QString &timeZone, const QString &label);
    void fail(const QString &error);

signals:
    void changed();
    // Found: the coordinates, the IANA time zone ("America/Chicago") and a label ("Chicago, IL").
    void found(double latitude, double longitude, const QString &timeZone, const QString &label);

private:
    void start();

    struct Native;
    Native *m_native = nullptr;
    bool m_busy = false;
    QString m_error;
};

} // namespace lumen
