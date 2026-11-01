#pragma once

#include "Device.h"
#include "lifx/Discovery.h"
#include "lifx/LanClient.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QTimer>

namespace lumen {

// Turns discovery results into Device objects, fills in their details, keeps their light
// state fresh by polling, and carries control commands from the UI to the LAN.
class DeviceManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    DeviceManager(lifx::LanClient *client, lifx::Discovery *discovery, QObject *parent = nullptr);

    QList<Device *> devices() const { return m_ordered; }
    int count() const { return m_ordered.size(); }
    Device *find(const QString &serial) const;

    // How often each device's light state is re-read. Default 5 s.
    void setPollInterval(int ms) { m_pollIntervalMs = ms; }
    // Consecutive failed polls before a device is shown as not responding. Default 2.
    void setOfflineThreshold(int misses) { m_offlineThreshold = misses; }

    Q_INVOKABLE void setPower(const QString &serial, bool on, int durationMs = 250);
    Q_INVOKABLE void setColor(const QString &serial, double hue, double saturation, double brightness,
                              int kelvin, int durationMs = 250);
    Q_INVOKABLE void setLabel(const QString &serial, const QString &label);
    Q_INVOKABLE void refresh(const QString &serial);

signals:
    void deviceAdded(lumen::Device *device);
    void countChanged();

private:
    void onDeviceSeen(const lifx::Serial &serial, const lifx::Endpoint &endpoint);
    void onPacket(const lifx::Packet &packet);
    void pollTick();

    void queryAll(Device *device);
    void queryLight(Device *device);
    void query(Device *device, lifx::MessageType type, std::function<void(const QByteArray &)> apply,
               lifx::LanClient::FailureHandler onFailure = {});
    void markResponsive(Device *device);
    void markMissed(Device *device);

    lifx::LanClient *m_client;
    lifx::Discovery *m_discovery;
    QHash<QString, Device *> m_devices;
    QList<Device *> m_ordered;
    QTimer m_pollTimer;
    QElapsedTimer m_clock;
    int m_pollIntervalMs = 5000;
    int m_offlineThreshold = 2;
};

} // namespace lumen
