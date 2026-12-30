#pragma once

#include "Config.h"
#include "Device.h"
#include "lifx/Discovery.h"
#include "lifx/LanClient.h"

#include <QElapsedTimer>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QTimer>

namespace lumen {

class HubLink;

// Turns discovery results into Device objects and keeps them in step with the devices themselves.
//
// Request/state, not command/response: Device fields are written only from State messages the
// device sends (applyState), whichever request prompted them. Controls send a request, record what
// was asked for as pending, and read the device back; the State reply is what changes the model.
class DeviceManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    // Lumen Hub is driving the lights: what's shown comes from the hub, and changes go to it.
    Q_PROPERTY(bool viaHub READ viaHub NOTIFY viaHubChanged)
    Q_PROPERTY(bool lanDirect READ lanDirect CONSTANT)   // set once, before the UI loads

public:
    // Timings and reliability come from `config`, live; without one the manager uses its own defaults.
    DeviceManager(lifx::LanClient *client, lifx::Discovery *discovery, Config *config = nullptr,
                  QObject *parent = nullptr);

    QList<Device *> devices() const { return m_ordered; }
    int count() const { return m_ordered.size(); }
    Device *find(const QString &serial) const;

    Config *config() const { return m_config; }

    // Lumen Hub. Lumen reaches the lights through it over DDS, or not at all: it shows what the hub
    // reports and sends it power and colour changes; while the hub isn't there, a change fails at once.
    // Renaming, moving rooms and the Workbench still go to the light directly (the hub has no command
    // for them yet); the hub picks up the result.
    void setHub(HubLink *hub);
    bool viaHub() const { return m_viaHub; }
    // Engineering (--lan): while the hub isn't connected, look for the lights on the local network,
    // poll them and drive them directly, as Lumen did before the hub. Off by default.
    void setLanDirect(bool on);
    bool lanDirect() const { return m_lanDirect; }
    // Shorthands for the corresponding Config values.
    void setPollInterval(int ms) { m_config->setValue(Config::PollIntervalMs, ms); }
    void setOfflineThreshold(int misses) { m_config->setValue(Config::OfflineAfterMisses, misses); }

    // Controls. The QML-callable forms are Reliable with the configured deadline; a negative
    // duration means the configured fade.
    Q_INVOKABLE void setPower(const QString &serial, bool on, int durationMs = -1) { setPower(serial, on, durationMs, reliable()); }
    Q_INVOKABLE void setColor(const QString &serial, double hue, double saturation, double brightness,
                              int kelvin, int durationMs = -1)
    {
        setColor(serial, hue, saturation, brightness, kelvin, durationMs, reliable());
    }
    Q_INVOKABLE void setLabel(const QString &serial, const QString &label) { setLabel(serial, label, reliable()); }
    Qos reliable() const { return Qos::reliable(m_config->value(Config::ReliableDeadlineMs)); }

    // Change one part of the colour, keeping the rest as requested or reported. `preview` is for
    // values streamed while a control is dragged: best effort, quick fade. Send the final value
    // without it so that one is Reliable.
    Q_INVOKABLE void setBrightness(const QString &serial, double brightness, bool preview = false);
    Q_INVOKABLE void setWhite(const QString &serial, int kelvin, bool preview = false);
    Q_INVOKABLE void setHueSaturation(const QString &serial, double hue, double saturation, bool preview = false);

    // Every online device in a group (room), or in the home. Device::kNoRoom selects the devices
    // that aren't in any room.
    Q_INVOKABLE void setGroupPower(const QString &groupId, bool on);
    Q_INVOKABLE void setAllPower(bool on);
    // Dims the lights that are on; if none are, turns the whole room on at this brightness.
    Q_INVOKABLE void setGroupBrightness(const QString &groupId, double brightness, bool preview = false);

    // The same change to several lights (a room, the house, a selection), by serial.
    Q_INVOKABLE void setPowerFor(const QStringList &serials, bool on);
    Q_INVOKABLE void setBrightnessFor(const QStringList &serials, double brightness, bool preview = false);
    Q_INVOKABLE void setWhiteFor(const QStringList &serials, int kelvin, bool preview = false);
    Q_INVOKABLE void setHueSaturationFor(const QStringList &serials, double hue, double saturation, bool preview = false);
    // Makes each of `to` look like `from`: its colour, brightness, white temperature and power, as
    // requested or reported. Reliable, with the configured fade.
    Q_INVOKABLE void copyLight(const QString &from, const QStringList &to);
    // Every device, for "all lights" views.
    Q_INVOKABLE QList<QObject *> allDevices() const { return { m_ordered.begin(), m_ordered.end() }; }

    void setPower(const QString &serial, bool on, int durationMs, const Qos &qos);
    void setColor(const QString &serial, double hue, double saturation, double brightness, int kelvin,
                  int durationMs, const Qos &qos);
    void setLabel(const QString &serial, const QString &label, const Qos &qos);
    Q_INVOKABLE void refresh(const QString &serial);
    Q_INVOKABLE void rescan() { m_discovery->scanNow(); }
    // Drops a device record, e.g. one left over from a light's setup network. It comes back,
    // freshly read, if the device is found again.
    Q_INVOKABLE void forget(const QString &serial);

    // A device as KnownDevices saves it: what it last reported, and where.
    static QJsonObject record(const Device *device);
    // Adds a device from a saved record, remembered and not responding until it answers. It is
    // polled like any other, at its last address; discovery finds it if that has changed. Ignored
    // if the device is already known.
    void restore(const QJsonObject &record);

    // Workbench actions.
    // Moves the device to an existing group (room), Reliable. `groupId` is the 32-hex-digit id.
    Q_INVOKABLE void setGroup(const QString &serial, const QString &groupId, const QString &groupLabel);
    // A fresh group id for a new room: LIFX rooms are an id and a name that each member stores.
    Q_INVOKABLE static QString newGroupId();
    // Pulses the light a few times (configurable) and returns it to its colour.
    Q_INVOKABLE void identify(const QString &serial);
    Q_INVOKABLE void reboot(const QString &serial);
    // Read-only messages the Workbench can send by hand; the reply shows up in the packet log.
    Q_INVOKABLE QVariantList rawMessages() const;
    Q_INVOKABLE void sendRaw(const QString &serial, int type);

signals:
    void deviceAdded(lumen::Device *device);
    void deviceRemoved(lumen::Device *device);   // the object is deleted later
    void countChanged();
    void viaHubChanged();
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
    void writeColor(Device *device, lifx::Hsbk color, bool preview);
    QList<Device *> groupMembers(const QString &groupId) const;
    void startWrite(Device *device, Attribute attribute, int durationMs, const Qos &qos);
    void attempt(Device *device, Attribute attribute, int id);
    void readBack(Device *device, Attribute attribute, int id);
    void settleConfirmed(Device *device);
    void fail(Device *device, Attribute attribute);
    static void clearDesired(Device *device, Attribute attribute);
    bool stillWanted(const Device *device, Attribute attribute, int id) const;
    QByteArray setPayload(const Device *device, Attribute attribute, int durationMs) const;
    void markResponsive(Device *device);
    void compareFirmware(quint32 productId);
    void markMissed(Device *device);
    void updateHubMode();
    void applyHub(const QString &hubId);
    bool sendToHub(Device *device, Attribute attribute, int durationMs);
    void applyConfig();
    int fade(int durationMs) const { return durationMs < 0 ? m_config->value(Config::FadeMs) : durationMs; }

    lifx::LanClient *m_client;
    lifx::Discovery *m_discovery;
    Config *m_config;
    QHash<QString, Device *> m_devices;
    QList<Device *> m_ordered;
    QTimer m_pollTimer;
    QElapsedTimer m_clock;
    int m_nextWriteId = 0;
    HubLink *m_hub = nullptr;
    bool m_viaHub = false;
    bool m_lanDirect = false;
    QHash<QString, qint64> m_hubTargets;   // per hub device: requestedAt of the target last applied
};

} // namespace lumen
