#pragma once

#include "lifx/LanClient.h"
#include "lifx/Messages.h"
#include "lifx/Packet.h"

#include <QElapsedTimer>
#include <QHostAddress>
#include <QObject>

class QUdpSocket;

namespace lumen::sim {

// A LAN-protocol-speaking stand-in for a LIFX bulb, for tests and UI development.
// It answers on its own UDP port, so many can run on localhost at once.
class FakeBulb : public QObject
{
    Q_OBJECT

public:
    struct State
    {
        QString label = QStringLiteral("Fake Bulb");
        lifx::Hsbk color{ 0, 0, 65535, 2700 };
        bool powered = true;
        lifx::Membership group;
        lifx::Membership location;
        quint32 product = 91;          // LIFX Color
        quint16 firmwareMajor = 3;
        quint16 firmwareMinor = 90;
        float signalMilliwatts = 1.6e-6f;   // about -58 dBm
        int waveforms = 0;                  // LightSetWaveform messages received (identify)
        int reboots = 0;
    };

    explicit FakeBulb(const lifx::Serial &serial, QObject *parent = nullptr);

    bool bind(const QHostAddress &address = QHostAddress::LocalHost, quint16 port = 0);
    lifx::Endpoint endpoint() const;
    const lifx::Serial &serial() const { return m_serial; }

    State &state() { return m_state; }

    // Fault injection.
    void setOffline(bool offline) { m_offline = offline; }
    void dropNext(int count) { m_dropNext = count; }
    // Acknowledge Set messages without applying them.
    void setIgnoreSets(bool ignore) { m_ignoreSets = ignore; }

    // Arrival time (ms since construction) of every packet this bulb has received.
    const QList<qint64> &arrivals() const { return m_arrivals; }

private:
    void onReadyRead();
    void handle(const lifx::Packet &packet, const QHostAddress &from, quint16 port);
    void reply(const lifx::Header &request, const QHostAddress &to, quint16 port, lifx::MessageType type,
               const QByteArray &payload);

    QUdpSocket *m_socket;
    lifx::Serial m_serial;
    State m_state;
    bool m_offline = false;
    int m_dropNext = 0;
    bool m_ignoreSets = false;
    QElapsedTimer m_clock;
    QList<qint64> m_arrivals;
};

} // namespace lumen::sim
