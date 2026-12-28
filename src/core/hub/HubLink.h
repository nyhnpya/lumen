#pragma once

#include "HubBus.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtNumeric>

#include <atomic>
#include <optional>

namespace lumen {

class Config;

// Lumen's link to Lumen Hub over Nexus DDS: joins the hub's domain, keeps the newest of what the hub
// publishes (devices, rooms, light state and targets), and sends it commands. DeviceManager uses it
// while the hub is there; without it, Lumen talks to the lights directly.
//
// Settings (saved): whether to use the hub, its domain, and its address. On a wired network Lumen
// finds the hub by multicast; the address is for a hub multicast doesn't reach, such as one on Wi-Fi.
class HubLink : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)   // this build has Nexus DDS
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY settingsChanged)
    Q_PROPERTY(int domain READ domain WRITE setDomain NOTIFY settingsChanged)
    Q_PROPERTY(QString address READ address WRITE setAddress NOTIFY settingsChanged)
    // Away from home: a Nexus Relay's "address:port". Set, Lumen Home reaches the hub through it, on relayDomain,
    // and domain and address above are not used. viaRelay: whether it names an address and a port.
    Q_PROPERTY(QString relay READ relay WRITE setRelay NOTIFY settingsChanged)
    Q_PROPERTY(bool viaRelay READ viaRelay NOTIFY settingsChanged)
    // Why the relay typed in Settings can't be used ("" when it can, or when there is none).
    Q_PROPERTY(QString relayError READ relayError NOTIFY settingsChanged)
    Q_PROPERTY(int relayDomain READ relayDomain NOTIFY settingsChanged)
    Q_PROPERTY(int joinedDomain READ joinedDomain NOTIFY settingsChanged)   // the domain Lumen Home is on
    // "off" (not enabled, or no Nexus), "looking" (on the bus, no hub yet), "connected", "error".
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY statusChanged)
    // The hub is vouching for its lights (their liveliness, which it asserts every couple of seconds).
    // False while it's on the bus but has gone quiet: the lights show what it last reported.
    Q_PROPERTY(bool lightsCurrent READ lightsCurrent NOTIFY statusChanged)
    // Since Lumen last joined, the home hasn't arrived from the hub yet (start-up, a new setting, back
    // from the background). loadingSlow: and it has taken longer than Settings › Hub allows.
    Q_PROPERTY(bool loading READ loading NOTIFY statusChanged)
    Q_PROPERTY(bool loadingSlow READ loadingSlow NOTIFY statusChanged)
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)
    Q_PROPERTY(int deviceCount READ deviceCount NOTIFY statusChanged)
    // The data model (home.idl's MODEL_VERSION): the hub's, from home_model (-1 until it says), and
    // this build's ("2.0"). Compatible while the hub hasn't said, or says the same major version;
    // a different major version means one of the two needs updating.
    Q_PROPERTY(int modelMajor READ modelMajor NOTIFY modelChanged)
    Q_PROPERTY(int modelMinor READ modelMinor NOTIFY modelChanged)
    Q_PROPERTY(QString hubVersion READ hubVersion NOTIFY modelChanged)
    Q_PROPERTY(QString appModel READ appModel CONSTANT)
    Q_PROPERTY(bool modelCompatible READ modelCompatible NOTIFY modelChanged)
    // The hub is connected and keeps scenes (a hub from before scenes doesn't).
    Q_PROPERTY(bool keepsScenes READ keepsScenes NOTIFY statusChanged)
    // Automations, as the hub keeps them: schedules (soonest first; see scheduleMap() for the keys)
    // and the home's place { known, latitude, longitude, timeZone, label, sunrise, sunset, dawn,
    // dusk } with today's sun times in ms (0 when the sun doesn't do it).
    Q_PROPERTY(QVariantList schedules READ schedules NOTIFY automationsChanged)
    Q_PROPERTY(QVariantMap place READ place NOTIFY automationsChanged)
    // AV receivers the hub keeps a connection to, by name: { id, name, address, connected, power,
    // volume (42.5), maxVolume, mute, input, soundMode, sources: [{ code, name }] }.
    Q_PROPERTY(QVariantList receivers READ receivers NOTIFY receiversChanged)
    // The sound modes a receiver can be asked for (codes): MOVIE, MUSIC, GAME, DIRECT, STEREO, AUTO.
    Q_PROPERTY(QStringList soundModes READ soundModes CONSTANT)
    // Thermostats the hub reaches (Nest), by name: { id, name, online, temperature, humidity, target,
    // targetLow, targetHigh (°C), mode ("off", "heat", "cool", "heat-cool"), eco, heating, cooling,
    // canHeat, canCool, scale ("C" or "F") }.
    Q_PROPERTY(QVariantList thermostats READ thermostats NOTIFY thermostatsChanged)
    // TVs the hub controls (a Samsung, an Apple TV), by name: { id, kind ("samsung", "appletv"),
    // name, model, pairing ("unpaired", "pairing", "paired", "denied"), waitingForPin (an Apple TV
    // shows a code: tvPin), error, connected (keys and apps go through), power ("off", "standby",
    // "on"), canWake, apps: [{ id, name }], app (the id on screen, or "") }.
    Q_PROPERTY(QVariantList tvs READ tvs NOTIFY tvsChanged)
    // The home's energy, as the hub estimates it; an empty map until the hub has sent it:
    // { watts (now), todayKwh, monthKwh, updated (ms),
    //   devices: [{ id, name, kind ("light", "tv", "appletv", "receiver", "climate"), watts,
    //               todayKwh, monthKwh }] most used this month first,
    //   months: [{ month ("2026-12"), kwh }] the last 12, oldest first, this month last }.
    Q_PROPERTY(QVariantMap energy READ energy NOTIFY energyChanged)
    // The weather of the home's place ("home", first) and the areas added, in order:
    // { id, name, region, isHome, unit ("F": °F and mph; "C": °C and km/h), temperature, feelsLike,
    //   humidity, windSpeed, windDirection, code (WMO), isDay, utcOffset (seconds, the area's clock),
    //   hours: [{ time, temperature, code, precipChance }] from this hour on,
    //   days: [{ date, high, low, code, precipChance, sunrise, sunset }] today first,
    //   updated, error }. Times in ms; updated 0 until the hub has fetched it.
    Q_PROPERTY(QVariantList weather READ weather NOTIFY weatherChanged)
    // This app's last place search, answered by the hub:
    // { text, results: [{ name, region, latitude, longitude, timeZone }], error, busy }.
    Q_PROPERTY(QVariantMap weatherSearch READ weatherSearch NOTIFY weatherSearchChanged)
    // The home's computers, as their Lumen Agents report them, present ones first, then by name:
    // { id, name, model, os, address, present (its agent is reporting), measured (watts from a sensor,
    //   not estimated), watts, cpuPercent, temperatureC (NaN when not known), uptimeS, lastSeen (ms),
    //   version (the agent's), source (how the watts were found) }.
    Q_PROPERTY(QVariantList computers READ computers NOTIFY computersChanged)
    // The home's timers, soonest first (ringing ones before all): { id, label, state ("running",
    // "paused", "ringing"), durationMs, endsAt (ms, while running), remainingMs (while paused),
    // rangAt (ms, once ringing), createdBy }. The hub keeps them; any screen can act on any.
    Q_PROPERTY(QVariantList timers READ timers NOTIFY timersChanged)
    // The home's light groups ("Downstairs"), by name: { id, name, lights: [serial…] }. The hub
    // keeps them; any screen can change them.
    Q_PROPERTY(QVariantList groups READ groups NOTIFY groupsChanged)
    // The scenes and groups that are on (the hub holds their lights, to put them back when they're
    // turned off): { id, kind ("scene" or "group"), sourceId, name, lights: [serial…], since }.
    Q_PROPERTY(QVariantList holds READ holds NOTIFY holdsChanged)
    // Operational: what can be watched, by name, as its parts report: { id, name, source, screen,
    // sound, state ("on", "off", "partly"), on, volumeKnown, volume, maxVolume, muted, parts: [{
    // device, name, role ("source", "sound", "between", "screen"), kind, input, ready, state }] }.
    // Worked out by the hub from the wiring and what each part reports.
    Q_PROPERTY(QVariantList watches READ watches NOTIFY watchesChanged)
    // Engineering: the AV wiring, each { id, from, fromPort, to, toInput, signal }.
    Q_PROPERTY(QVariantList wiring READ wiring NOTIFY wiringChanged)
    // The home's use over time, for charts: { day, week, month }, each { by ("hour" or "day"),
    // periods: [{ start (ms), kwh, kinds: { light: kWh, tv: kWh, … } }] }, oldest first, the
    // current hour or day last. A range is missing until the hub has sent it.
    Q_PROPERTY(QVariantMap energyHistory READ energyHistory NOTIFY energyHistoryChanged)
    // The hub's own settings (model 2.6), in the hub's order, each with its description:
    // { name ("pollIntervalMs", "tv.tv2.mac", "mail.server"), kind ("number", "text", "switch"),
    //   value (a number, text, or for a switch true/false), group, label, unit, min, max, step,
    //   defaultValue, choices: [text…] (empty: any text), help, applies ("now", "nextStart",
    //   "learned": the hub learns it from the device, so it's shown, not changed), error (why the hub
    //   refused the last change; "" none) }. Empty until the hub has sent them.
    Q_PROPERTY(QVariantList hubSettings READ hubSettings NOTIFY hubSettingsChanged)

public:
    static inline const int kDefaultDomain = 157;
    static inline const int kRelayDomain = 151;
    static inline const int kSandboxDomain = 158;   // lumen --sandbox, away from the home hub

    // `persistent`: settings from and to QSettings. `qosFile`: where the peer list is written.
    explicit HubLink(bool persistent, const QString &qosFile, QObject *parent = nullptr);
    // Timings (thermostatConfirmS) come from `config`, live; without one, the field's default.
    // The settings, among them the discovery timing the bus joins with: joins again when those differ from
    // what it joined with (the bus opened before the settings were read, or they were changed).
    void setConfig(Config *config);
    ~HubLink() override;

    // Open the link again: on iPad, after the app was paused in the background, when the hub has
    // forgotten it (its lease is 100 s) and the sockets may not have survived.
    void resume();

    bool available() const { return hub::Bus::available(); }
    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled);
    int domain() const { return m_domain; }
    void setDomain(int domain);
    QString address() const { return m_address; }
    void setAddress(const QString &address);
    QString relay() const { return m_relay; }
    void setRelay(const QString &relay);
    bool viaRelay() const { return !m_relay.isEmpty() && relayError().isEmpty(); }
    QString relayError() const;
    int relayDomain() const { return m_relayDomain; }
    int joinedDomain() const { return viaRelay() ? m_relayDomain : m_domain; }

    QString status() const;
    bool connected() const { return m_present; }
    bool lightsCurrent() const { return m_lightsLive; }
    bool loading() const { return available() && m_enabled && m_error.isEmpty() && !m_homeArrived; }
    bool loadingSlow() const { return loading() && m_slow; }
    int modelMajor() const { return m_model.major; }
    int modelMinor() const { return m_model.minor; }
    QString hubVersion() const { return QString::fromStdString(m_model.hubVersion); }
    static QString appModel() { return QStringLiteral("%1.%2").arg(LUMEN_MODEL_MAJOR).arg(LUMEN_MODEL_MINOR); }
    bool modelCompatible() const { return m_model.major < 0 || m_model.major == LUMEN_MODEL_MAJOR; }
    QString error() const { return m_error; }
    int deviceCount() const { return int(m_devices.size()); }
    bool keepsScenes() const { return m_present && m_keepsScenes; }

    // The newest of each, by id.
    const QHash<QString, hub::DeviceRecord> &devices() const { return m_devices; }
    const hub::RoomRecord *room(const QString &id) const;
    const hub::StateRecord *state(const QString &deviceId) const;
    const hub::TargetRecord *target(const QString &deviceId) const;

    // Sends a command (client is filled in). @return false if not connected or the send fails.
    bool send(hub::Command command);

    // The scenes the hub keeps, by id.
    const QHash<QString, hub::SceneRecord> &scenes() const { return m_scenes; }
    // Asks the hub to capture, capture again, put, remove or apply a scene (SceneStore does this).
    // @return false if the hub isn't there to keep scenes, or the send fails.
    bool sendScene(hub::SceneAction action, const hub::SceneRecord &scene, const std::vector<std::string> &rooms = {});

    QVariantList receivers() const;
    QStringList soundModes() const;
    // Ask a receiver for something; what it reports back shows in `receivers`. @return false if
    // the hub isn't connected or the send fails.
    Q_INVOKABLE bool receiverPower(const QString &id, bool on);
    Q_INVOKABLE bool receiverVolume(const QString &id, double volume);   // 0 to maxVolume, half steps
    Q_INVOKABLE bool receiverStep(const QString &id, int direction);     // +1 up, -1 down
    Q_INVOKABLE bool receiverMute(const QString &id, bool on);
    Q_INVOKABLE bool receiverInput(const QString &id, const QString &code);
    Q_INVOKABLE bool receiverSoundMode(const QString &id, const QString &mode);

    QVariantList thermostats() const;
    // Ask a thermostat for something (°C); what it reports back shows in `thermostats`. A target or
    // range asked for is kept as asked (wantTarget, wantLow, wantHigh in `thermostats`) until the
    // thermostat reports it, or until Config's thermostatConfirmS passes (then `unconfirmed` is set
    // until the next ask). @return false if the hub isn't connected or the send fails.
    Q_INVOKABLE bool thermostatTarget(const QString &id, double celsius);
    Q_INVOKABLE bool thermostatRange(const QString &id, double low, double high);
    Q_INVOKABLE bool thermostatMode(const QString &id, const QString &mode);
    Q_INVOKABLE bool thermostatEco(const QString &id, bool eco);

    QVariantList tvs() const;
    QVariantMap energy() const;
    QVariantList weather() const;
    QVariantMap weatherSearch() const;
    // Weather areas, through the hub: search for places by name (busy until the hub answers), add
    // one of the results, remove one (not the home's), or move one to `order` (1 and on).
    Q_INVOKABLE void weatherSearchFor(const QString &text);
    Q_INVOKABLE void weatherAdd(const QVariantMap &found);
    Q_INVOKABLE void weatherRemove(const QString &id);
    Q_INVOKABLE void weatherMove(const QString &id, int order);
    QVariantList computers() const;
    // No longer one of the home's: the hub forgets it (it comes back if its agent reports again).
    Q_INVOKABLE void forgetComputer(const QString &id);
    QVariantList timers() const;
    // A new timer of `ms` (a second to a day), with an optional label. @return false if the hub isn't connected.
    Q_INVOKABLE bool startTimer(const QString &label, qint64 ms);
    Q_INVOKABLE void pauseTimer(const QString &id);
    Q_INVOKABLE void resumeTimer(const QString &id);
    // `ms` more; a ringing timer starts again with it.
    Q_INVOKABLE void addToTimer(const QString &id, qint64 ms);
    Q_INVOKABLE void cancelTimer(const QString &id);
    // Silences a ringing timer, on every screen.
    Q_INVOKABLE void dismissTimer(const QString &id);
    QVariantList groups() const;
    // Adds a light group (`id` empty) or replaces one, with these lights (serials).
    // @return false if the hub isn't connected or there's no name.
    Q_INVOKABLE bool putGroup(const QString &id, const QString &name, const QStringList &serials);
    Q_INVOKABLE void removeGroup(const QString &id);
    // Switches a group's lights on; off puts them back as they were before (or all off).
    Q_INVOKABLE void groupOn(const QString &id);
    Q_INVOKABLE void groupOff(const QString &id);
    QVariantList holds() const;
    QVariantList watches() const;
    QVariantList wiring() const;
    // Ask a watch for something; what its parts report back shows in `watches`. Power turns every
    // part on or off; volume, a step and mute go to whatever makes the sound; a key to the source.
    // @return false if the hub isn't connected or the send fails.
    Q_INVOKABLE bool watchPower(const QString &id, bool on);
    Q_INVOKABLE bool watchVolume(const QString &id, double volume);
    Q_INVOKABLE bool watchStep(const QString &id, int direction);
    Q_INVOKABLE bool watchMute(const QString &id, bool on);
    Q_INVOKABLE bool watchKey(const QString &id, const QString &key);
    // Engineering: add or replace a link (`id` empty: a new one), or remove one.
    Q_INVOKABLE bool putLink(const QString &id, const QString &from, const QString &fromPort, const QString &to,
                             const QString &toInput, const QString &signal);
    Q_INVOKABLE bool removeLink(const QString &id);
    QVariantMap energyHistory() const;
    QVariantList hubSettings() const;
    // Asks the hub to change one of its settings: a number (or true/false for a switch), or text. The
    // hub checks it against the setting's description; what it settles on shows in `hubSettings`.
    // @return false if the hub isn't connected, there's no such setting, or it's learned.
    Q_INVOKABLE bool setHubSetting(const QString &name, const QVariant &value);
    // Whether the hub holds this scene or group (it's on). `kind`: "scene" or "group".
    Q_INVOKABLE bool isHeld(const QString &kind, const QString &sourceId) const;
    // About to apply a scene: the hub notes how its lights are first (SceneStore does this).
    bool holdScene(const QString &sceneId);
    // Turns a scene off: its lights back as they were before it.
    Q_INVOKABLE void sceneOff(const QString &sceneId);
    // Ask a TV for something; what it does shows in `tvs`. Keys: up, down, left, right, select,
    // back, home, menu, volumeUp, volumeDown, mute, play, pause, stop, rewind, forward, channelUp,
    // channelDown, info, source. Inputs: HDMI (the next HDMI, pressed again). @return false if the hub isn't connected
    // or the send fails.
    Q_INVOKABLE bool tvPower(const QString &id, bool on);
    Q_INVOKABLE bool tvKey(const QString &id, const QString &key);
    Q_INVOKABLE bool tvApp(const QString &id, const QString &appId);
    Q_INVOKABLE bool tvInput(const QString &id, const QString &input);
    Q_INVOKABLE bool tvPair(const QString &id);
    Q_INVOKABLE bool tvForget(const QString &id);
    Q_INVOKABLE bool tvPin(const QString &id, const QString &pin);

    QVariantList schedules() const;
    QVariantMap place() const;
    // Asks the hub to add or change a schedule (by id) from a map with scheduleMap()'s keys, or to
    // remove one; the hub's Schedule topic then shows it. @return false if not connected.
    Q_INVOKABLE bool saveSchedule(const QVariantMap &schedule);
    Q_INVOKABLE bool removeSchedule(const QString &id);
    // Tells the hub where the home is: for sunrise and sunset, and its clock.
    Q_INVOKABLE bool setPlace(double latitude, double longitude, const QString &timeZone, const QString &label);
    Q_INVOKABLE static QString newScheduleId();
    // A schedule as QML sees it: id, name, enabled, days (bit 0 Sunday), atKind ("time", "sunrise",
    // "sunset", "dawn", "dusk"), atMinutes, turnOn, brightness / hue / saturation / kelvin (each
    // null when not set), fadeMs, targets (Device.id or Room.id; empty for every light),
    // offAfterMinutes, offAtKind ("" for none), offAtMinutes, nextOn, nextOff, lastRun (ms; 0 none).
    static QVariantMap scheduleMap(const hub::ScheduleRecord &s);
    static hub::ScheduleRecord scheduleRecord(const QVariantMap &m);

signals:
    void settingsChanged();
    void statusChanged();
    // Records for these devices (Device.id) arrived or changed, rooms included.
    void updated(const QSet<QString> &deviceIds);
    // These devices were removed from the hub (forgotten there), not just out of reach.
    void removed(const QStringList &deviceIds);
    void automationsChanged();
    void scenesChanged();
    void receiversChanged();
    void thermostatsChanged();
    void tvsChanged();
    void energyChanged();
    void weatherChanged();
    void weatherSearchChanged();
    void computersChanged();
    void timersChanged();
    void groupsChanged();
    void watchesChanged();
    void wiringChanged();
    void holdsChanged();
    void energyHistoryChanged();
    void hubSettingsChanged();
    void modelChanged();

private:
    void reopen();
    void drain();
    void save();
    bool sendAv(const QString &id, hub::AvAction action, bool on, int32_t value, const QString &text);
    bool sendThermostat(const QString &id, hub::ThermostatAction action, double target, double low, double high,
                        hub::ThermostatMode mode, bool eco);
    bool sendTv(const QString &id, hub::TvAction action, bool on, const QString &text);
    static std::string clientName();

    bool m_persistent;
    QString m_qosFile;
    QString m_security;   // the DDS Security directory; empty: the domain is open
    // With DDS Security, a participant whose handshake with the hub failed (a slow start, a lost packet) is kept
    // out until it leaves: so when the hub hasn't been heard for kRejoinMs since joining, join again as a new one.
    static constexpr int kRejoinMs = 120000;
    QTimer m_rejoin;
    QElapsedTimer m_looking;
    // Since the bus was last opened, to log how long finding the hub and its first data take.
    // The discovery timing the bus last joined with.
    int m_joinedHeartbeatMs = 0;
    int m_joinedLeaseS = 0;
    QElapsedTimer m_opened;
    bool m_loggedFound = false;
    bool m_loggedData = false;
    bool m_enabled = true;
    int m_domain = kDefaultDomain;
    QString m_address;
    // Away from home (settings hub/relay and hub/relayDomain): a Nexus Relay's "address:port", and the domain it
    // carries the home's topics to. With a relay, Lumen joins that domain through it instead of m_domain.
    QString m_relay;
    int m_relayDomain = kRelayDomain;
    // m_relay's port, or 0 when it doesn't name an address and a port; and its address.
    int relayPort() const;
    QString relayAddress() const;
    QString m_error;
    bool m_present = false;
    bool m_lightsLive = true;
    bool m_homeArrived = false;   // the hub and its lights, since the last join
    bool m_slow = false;          // ...and they took longer than HubSlowS
    QTimer m_slowTimer;
    hub::ModelRecord m_model;
    bool m_keepsScenes = false;
    hub::Bus m_bus;
    std::atomic<bool> m_drainQueued{ false };

    QHash<QString, hub::DeviceRecord> m_devices;
    QHash<QString, hub::RoomRecord> m_rooms;
    QHash<QString, hub::StateRecord> m_states;
    QHash<QString, hub::TargetRecord> m_targets;
    QHash<QString, hub::ScheduleRecord> m_schedules;
    QHash<QString, hub::SceneRecord> m_scenes;
    QHash<QString, hub::AvReceiverRecord> m_receivers;
    QHash<QString, hub::ThermostatRecord> m_thermostats;
    // What this app asked a thermostat for (°C, NaN: nothing), kept until the thermostat reports it.
    struct ThermostatWant
    {
        double target = qQNaN();
        double low = qQNaN();
        double high = qQNaN();
        QElapsedTimer since;
        bool unconfirmed = false;   // the wait ran out without the thermostat reporting it
    };
    QHash<QString, ThermostatWant> m_thermostatWants;
    QTimer m_thermostatWait;
    Config *m_config = nullptr;
    int thermostatConfirmMs() const;
    int discoveryHeartbeatMs() const;
    int leaseS() const;
    int slowS() const;
    // Lets go of what the thermostats now report; with `expire`, also of what has waited too long.
    bool settleThermostats(bool expire);
    QHash<QString, hub::TvRecord> m_tvs;
    std::optional<hub::EnergyRecord> m_energy;
    QHash<QString, hub::WeatherRecord> m_weather;
    std::optional<hub::WeatherSearchRecord> m_weatherSearch;   // this app's
    QHash<QString, hub::ComputerRecord> m_computers;
    QHash<QString, hub::TimerRecord> m_timers;
    QHash<QString, hub::LightGroupRecord> m_groups;
    QHash<QString, hub::WatchRecord> m_watches;
    QHash<QString, hub::AvLinkRecord> m_links;
    QHash<QString, hub::HoldRecord> m_holds;
    QHash<QString, hub::EnergyHistoryRecord> m_energyHistory;
    QHash<QString, hub::HubSettingRecord> m_settings;
    QString m_searchText;   // asked; busy until the hub's answer to it comes
    bool m_searchBusy = false;
    hub::PlaceRecord m_place;
};

} // namespace lumen
