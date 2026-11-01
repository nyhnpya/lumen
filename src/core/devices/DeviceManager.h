#pragma once

#include "Device.h"
#include "lifx/Discovery.h"
#include "lifx/LanClient.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QTimer>

namespace lumen {

// Turns discovery results into Device objects and keeps them in step with the devices themselves.
//
// Request/state, not command/response: Device fields are written only from State messages the
// device sends (applyState), whichever request prompted them. Controls send a request, record what
// was asked for as pending, and read the device back; the State reply is what changes the model.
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

    // Controls. The QML-callable forms are Reliable with the default deadline.
    Q_INVOKABLE void setPower(const QString &serial, bool on, int durationMs = 250) { setPower(serial, on, durationMs, Qos{}); }
    Q_INVOKABLE void setColor(const QString &serial, double hue, double saturation, double brightness,
                              int kelvin, int durationMs = 250)
    {
        setColor(serial, hue, saturation, brightness, kelvin, durationMs, Qos{});
    }
    Q_INVOKABLE void setLabel(const QString &serial, const QString &label) { setLabel(serial, label, Qos{}); }
    void setPower(const QString &serial, bool on, int durationMs, const Qos &qos);
    void setColor(const QString &serial, double hue, double saturation, double brightness, int kelvin,
                  int durationMs, const Qos &qos);
    void setLabel(const QString &serial, const QString &label, const Qos &qos);
    Q_INVOKABLE void refresh(const QString &serial);

signals:
    void deviceAdded(lumen::Device *device);
    void countChanged();
    // A Reliable request finished: the device reported the value, or the deadline passed first.
    // Not emitted when a newer request for the same attribute replaces it.
    void requestSettled(lumen::Device *device, bool confirmed);

private:
    void onDeviceSeen(const lifx::Serial &serial, const lifx::Endpoint &endpoint);
    void onPacket(const lifx::Packet &packet);
    void applyState(Device *device, const lifx::Packet &packet);
    void pollTick();

    void queryAll(Device *device);
    void queryLight(Device *device);
    void query(Device *device, lifx::MessageType type, lifx::LanClient::ReplyHandler onReply = {},
               lifx::LanClient::FailureHandler onFailure = {});

    // Delivery of control requests; see Qos.h.
    using Attribute = Device::Attribute;
    void startWrite(Device *device, Attribute attribute, int durationMs, const Qos &qos);
    void attempt(Device *device, Attribute attribute, int id);
    void readBack(Device *device, Attribute attribute, int id);
    void settleConfirmed(Device *device);
    void fail(Device *device, Attribute attribute);
    static void clearDesired(Device *device, Attribute attribute);
    bool stillWanted(const Device *device, Attribute attribute, int id) const;
    QByteArray setPayload(const Device *device, Attribute attribute, int durationMs) const;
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
    int m_nextWriteId = 0;
};

} // namespace lumen
