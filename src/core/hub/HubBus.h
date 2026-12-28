#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// Lumen's side of Lumen Hub on Nexus DDS, with no Qt in it: Nexus headers and Qt's keyword macros
// (signals, emit) don't mix, so HubBus.cpp is the only file that sees Nexus, and HubLink is the Qt
// face of it. The types mirror home.idl (a copy of lumen-hub's idl/home.idl).
//
// Built without Nexus (no SDK found), available() is false and open() fails; the app then talks
// to the lights directly, as it always has.
namespace lumen::hub {

enum class Reachability { Reachable, NotResponding, NotSeen };

struct DeviceRecord
{
    std::string id;          // "lifx-d073d5123456"
    std::string name;
    std::string roomId;      // "lifx-<group uuid>", or empty
    std::string specId;      // "lifx-<product id>"
    std::string hardwareId;  // "d0:73:d5:12:34:56"
    std::string firmware;    // "3.90"
    std::string address;     // "192.168.1.42:56700"
    int64_t firstSeen = 0;   // ms since the epoch
    int64_t lastSeen = 0;
};

struct RoomRecord
{
    std::string id;
    std::string name;
};

struct StateRecord
{
    std::string deviceId;
    Reachability reachability = Reachability::NotSeen;
    bool on = false;
    float brightness = 0;    // 0-1
    float hue = 0;           // degrees
    float saturation = 0;    // 0-1
    int32_t kelvin = 0;
    int64_t reportedAt = 0;
};

struct TargetRecord
{
    std::string deviceId;
    bool powerPending = false;
    bool on = false;
    bool colorPending = false;
    float brightness = 0;
    float hue = 0;
    float saturation = 0;
    int32_t kelvin = 0;
    std::string lastFailure;
    int64_t requestedAt = 0;
};

// A change for the hub to make: one light (deviceId), a room (roomId), or every light.
struct Command
{
    std::string client;
    std::string deviceId;
    std::string roomId;
    bool setPower = false;
    bool on = false;
    bool setBrightness = false;
    float brightness = 0;
    bool setHue = false;
    float hue = 0;
    bool setSaturation = false;
    float saturation = 0;
    bool setKelvin = false;
    int32_t kelvin = 0;
    int32_t durationMs = -1;   // -1: the hub's default fade
    int64_t sentAt = 0;
};

// Where the home is, with today's sun times (ms; 0 when the sun doesn't do it).
struct PlaceRecord
{
    bool known = false;
    double latitude = 0;
    double longitude = 0;
    std::string timeZone;    // "America/Chicago"
    std::string label;       // "Chicago, IL"
    int64_t sunrise = 0;
    int64_t sunset = 0;
    int64_t dawn = 0;
    int64_t dusk = 0;
};

// A moment of the home's day: kind 0 time (minutes after midnight), 1 sunrise, 2 sunset, 3 dawn,
// 4 dusk (minutes = offset).
struct WhenRecord
{
    int32_t kind = 0;
    int32_t minutes = 0;
};

// A schedule (home.idl's Schedule); the last three are the hub's.
struct ScheduleRecord
{
    std::string id;
    std::string name;
    bool enabled = true;
    uint8_t days = 0x7F;     // bit 0 Sunday ... bit 6 Saturday
    WhenRecord at;
    bool turnOn = true;
    bool setBrightness = false;
    float brightness = 1;
    bool setHue = false;
    float hue = 0;
    bool setSaturation = false;
    float saturation = 0;
    bool setKelvin = false;
    int32_t kelvin = 2700;
    int32_t fadeMs = -1;
    std::vector<std::string> targets;   // Device.id or Room.id; empty: every light
    int32_t offAfterMinutes = 0;
    bool hasOffAt = false;
    WhenRecord offAt;
    int64_t nextOn = 0;
    int64_t nextOff = 0;
    int64_t lastRun = 0;
};

// One light's part of a scene. `fields`: 1 hue, 2 saturation, 4 brightness, 8 kelvin, 16 power.
struct SceneLightRecord
{
    std::string deviceId;    // "lifx-" and the serial in hex
    std::string label;
    std::string room;
    uint8_t fields = 31;
    bool on = false;
    float hue = 0;           // degrees
    float saturation = 0;    // 0-1
    float brightness = 0;    // 0-1
    int32_t kelvin = 3500;
};

// A scene, as the hub keeps it.
struct SceneRecord
{
    std::string id;
    std::string name;
    int32_t fadeMs = 500;
    std::vector<SceneLightRecord> lights;
    int64_t created = 0;     // ms
    int64_t modified = 0;
};

// What a scene command asks for (home.idl's SceneAction).
enum class SceneAction : int32_t { Capture = 0, Recapture = 1, Put = 2, Remove = 3, Apply = 4 };

// An AV receiver (a Denon AVR), as the hub last heard from it. Volume is on the receiver's own
// 0-98 scale, in tenths (425: 42.5).
struct AvSourceRecord
{
    std::string code;        // "SAT/CBL", "GAME1"
    std::string name;        // the name set on the receiver ("PS4")
};

struct AvReceiverRecord
{
    std::string id;
    std::string name;        // "Denon AVR-X1800H"
    std::string address;
    bool connected = false;  // false: the rest is as last known
    bool power = false;
    int32_t volume = 0;      // tenths
    int32_t maxVolume = 980;
    bool mute = false;
    std::string input;       // an AvSourceRecord.code
    std::string soundMode;   // as reported ("MULTI CH IN")
    std::vector<AvSourceRecord> sources;
    int64_t updated = 0;     // ms
};

// What a receiver command asks for (home.idl's AvAction).
enum class AvAction : int32_t { Power = 0, Volume = 1, VolumeStep = 2, Mute = 3, Input = 4, SoundMode = 5 };

// A thermostat (a Nest), as last reported. Temperatures in °C; `scale` is how it shows them.
enum class ThermostatMode : int32_t { Off = 0, Heat = 1, Cool = 2, HeatCool = 3 };

struct ThermostatRecord
{
    std::string id;
    std::string name;
    bool online = false;
    float temperature = 0;
    float humidity = -1;     // percent; < 0 unknown
    float target = 0;
    float targetLow = 0;
    float targetHigh = 0;
    ThermostatMode mode = ThermostatMode::Off;
    bool eco = false;
    bool heating = false;
    bool cooling = false;
    bool canHeat = false;
    bool canCool = false;
    std::string scale;       // "C" or "F"
    int64_t updated = 0;
};

// What a thermostat command asks for (home.idl's ThermostatAction).
enum class ThermostatAction : int32_t { Target = 0, Range = 1, Mode = 2, Eco = 3 };

// A TV (a Samsung) or a box (an Apple TV), as the hub last heard from it.
enum class TvPower : int32_t { Off = 0, Standby = 1, On = 2 };
enum class TvPairing : int32_t { Unpaired = 0, Pairing = 1, Paired = 2, Denied = 3 };

struct TvAppRecord
{
    std::string id;     // the TV's ("3201907018807")
    std::string name;   // "Netflix"
};

struct TvRecord
{
    std::string id;
    std::string kind;        // "samsung" or "appletv"
    std::string name;
    std::string model;
    std::string address;
    TvPairing pairing = TvPairing::Unpaired;
    bool waitingForPin = false;   // an Apple TV pairing: it shows a code to send (TvAction::Pin)
    std::string error;            // why the last pairing failed
    bool connected = false;  // the remote channel is open: keys and apps go through
    TvPower power = TvPower::Off;
    bool canWake = false;    // the hub can turn it on from off
    std::vector<TvAppRecord> apps;
    std::string app;         // TvAppRecord.id on screen; "" none
    int64_t updated = 0;
};

// What a TV command asks for (home.idl's TvAction).
enum class TvAction : int32_t { Power = 0, Key = 1, App = 2, Input = 3, Pair = 4, Forget = 5, Pin = 6 };

// The home's energy, as the hub estimates it (home.idl's EnergySummary): now, today, this month.
struct EnergyUseRecord
{
    std::string id;
    std::string name;
    std::string kind;        // "light", "tv", "appletv", "receiver", "climate"
    double watts = 0;        // now
    double todayWh = 0;
    double monthWh = 0;
};

struct EnergyMonthRecord
{
    std::string month;       // "2026-12", the home's
    double wh = 0;
};

struct EnergyRecord
{
    double watts = 0;
    double todayWh = 0;
    double monthWh = 0;
    std::vector<EnergyUseRecord> devices;   // most used this month first
    std::vector<EnergyMonthRecord> months;  // oldest first; this month last
    int64_t updated = 0;
};

// An area's weather, as the hub fetched it (home.idl's Weather): the home's ("home") or one added.
struct WeatherHourRecord
{
    int64_t time = 0;        // ms, the hour's start
    double temperature = 0;
    int32_t code = 0;        // WMO weather code
    double precipChance = 0; // percent
};

struct WeatherDayRecord
{
    int64_t date = 0;        // ms, the area's midnight
    double high = 0;
    double low = 0;
    int32_t code = 0;
    double precipChance = 0;
    int64_t sunrise = 0;     // ms; 0 when the sun doesn't rise
    int64_t sunset = 0;
};

struct WeatherRecord
{
    std::string id;
    std::string name;
    std::string region;
    double latitude = 0;
    double longitude = 0;
    std::string timeZone;
    int32_t order = 0;       // the home's 0
    bool isHome = false;
    std::string unit;        // "F" (mph) or "C" (km/h)
    double temperature = 0;
    double feelsLike = 0;
    double humidity = 0;
    double windSpeed = 0;
    double windDirection = 0;
    int32_t code = 0;
    bool isDay = true;
    int32_t utcOffset = 0;   // seconds: the area's clock now
    std::vector<WeatherHourRecord> hours;
    std::vector<WeatherDayRecord> days;   // today first
    int64_t updated = 0;     // ms; 0 until fetched
    std::string error;
};

// A place a search found (home.idl's WeatherFound).
struct WeatherFoundRecord
{
    std::string name;
    std::string region;
    double latitude = 0;
    double longitude = 0;
    std::string timeZone;
};

// A client's last place search (home.idl's WeatherSearch).
struct WeatherSearchRecord
{
    std::string client;
    std::string text;
    std::vector<WeatherFoundRecord> results;
    bool busy = false;
    std::string error;
    int64_t updated = 0;
};

// Which version of the data model the hub speaks (home.idl's ModelInfo, on home_model).
struct ModelRecord
{
    int32_t major = -1;
    int32_t minor = -1;
    std::string hubVersion;   // "0.1.0 (build 20)"
    int64_t updated = 0;
};

// A computer of the home's, as Lumen Agent reports it and the hub keeps it (home.idl's Computer).
struct ComputerRecord
{
    std::string id;
    std::string name;
    std::string model;
    std::string os;
    std::string address;
    std::string version;
    float watts = 0;
    bool measured = false;
    std::string source;
    float cpuPercent = 0;
    bool hasTemperature = false;
    float temperatureC = 0;
    int64_t uptimeS = 0;
    int32_t reportMs = 0;
    bool present = false;
    int64_t firstSeen = 0;
    int64_t lastSeen = 0;
};

// A countdown timer of the home's (home.idl's Timer, model 2.1).
enum class TimerState : int32_t { Running = 0, Paused = 1, Ringing = 2 };
struct TimerRecord
{
    std::string id;
    std::string label;
    TimerState state = TimerState::Running;
    int64_t durationMs = 0;
    int64_t endsAt = 0;        // ms, while running
    int64_t remainingMs = 0;   // while paused
    int64_t rangAt = 0;        // ms, once ringing
    std::string createdBy;
    int64_t created = 0;
};

// What a timer command asks for (home.idl's TimerAction).
enum class TimerAction : int32_t { Start = 0, Pause = 1, Resume = 2, Add = 3, Cancel = 4, Dismiss = 5 };

// A group of lights the household names, from any rooms (home.idl's LightGroup, model 2.2).
struct LightGroupRecord
{
    std::string id;
    std::string name;
    std::vector<std::string> lights;   // Device.ids
    int64_t created = 0;
    int64_t modified = 0;
};

// The home's use over time, by kind (home.idl's EnergyHistory, model 2.2).
struct EnergyPeriodRecord
{
    int64_t start = 0;
    double wh = 0;
    std::vector<std::pair<std::string, double>> kinds;   // kind, Wh
};
struct EnergyHistoryRecord
{
    std::string range;   // "day", "week" or "month"
    std::string by;      // "hour" or "day"
    std::vector<EnergyPeriodRecord> periods;
    int64_t updated = 0;
};

// What a light group command asks for (home.idl's LightGroupAction).
enum class GroupAction : int32_t { Put = 0, Remove = 1, On = 2, Off = 3 };

// A scene or group that's on, and the lights it still holds (home.idl's LightHold, model 2.2).
struct HoldRecord
{
    std::string id;         // "scene:<id>" or "group:<id>"
    std::string kind;       // "scene" or "group"
    std::string sourceId;
    std::string name;
    std::vector<std::string> lights;   // Device.ids
    int64_t since = 0;
};

// What a hold command asks for (home.idl's LightHoldAction).
enum class HoldAction : int32_t { Take = 0, Release = 1 };

// How the house is wired: one device's output into another's input (home.idl's AvLink, model 2.3).
// Engineering data.
struct AvLinkRecord
{
    std::string id;
    std::string from;
    std::string fromPort;
    std::string to;
    std::string toInput;
    std::string signal;   // "av", "video" or "audio"
};

// What an AV link command asks for (home.idl's AvLinkAction).
enum class AvLinkAction : int32_t { Put = 0, Remove = 1 };

// Something to watch, as its parts report (home.idl's Watch, model 2.3). Operational data.
struct WatchPartRecord
{
    std::string device;
    std::string name;
    std::string role;    // "source", "sound", "between", "screen"
    std::string kind;    // "appletv", "samsung", "receiver", ""
    std::string input;
    bool ready = false;
    std::string state;
};
struct WatchRecord
{
    std::string id;
    std::string name;
    std::string source;
    std::string screen;
    std::string sound;
    std::string state;   // "on", "off", "partly"
    std::vector<WatchPartRecord> parts;
    bool volumeKnown = false;
    float volume = 0;
    float maxVolume = 0;
    bool muted = false;
};

// What a watch command asks for (home.idl's WatchAction).
enum class WatchAction : int32_t { On = 0, Off = 1, Volume = 2, Step = 3, Mute = 4, Key = 5 };

// One of the hub's own settings, with its description (home.idl's HubSetting, model 2.6): a timing, an
// address, a TV's MAC, the mail account's server. Kept on the hub; any screen can change one.
enum class HubSettingKind : int32_t { Number = 0, Text = 1, Switch = 2 };
enum class HubSettingApplies : int32_t { Now = 0, NextStart = 1, Learned = 2 };
struct HubSettingRecord
{
    std::string name;        // "pollIntervalMs", "tv.tv2.mac", "mail.server"
    HubSettingKind kind = HubSettingKind::Number;
    double number = 0;       // Number and Switch (1 on, 0 off)
    std::string text;        // Text
    std::string group;
    std::string label;
    std::string unit;
    double min = 0;
    double max = 0;
    double step = 1;
    double defaultNumber = 0;
    std::string defaultText;
    std::string choices;     // comma-separated; "" any text
    std::string help;
    HubSettingApplies applies = HubSettingApplies::Now;
    int32_t order = 0;
    std::string error;       // why the last change was refused; "" none
    int64_t updated = 0;
};

// What a weather command asks for (home.idl's WeatherAction).
enum class WeatherAction : int32_t { Add = 0, Remove = 1, Move = 2, Search = 3 };

// What arrived since the last take(): the newest of each, and what was disposed.
struct Updates
{
    std::vector<DeviceRecord> devices;
    std::vector<std::string> goneDevices;
    std::vector<RoomRecord> rooms;
    std::vector<std::string> goneRooms;
    std::vector<StateRecord> states;
    std::vector<TargetRecord> targets;
    std::vector<PlaceRecord> places;
    std::vector<ScheduleRecord> schedules;
    std::vector<std::string> goneSchedules;
    std::vector<SceneRecord> scenes;
    std::vector<std::string> goneScenes;
    std::vector<AvReceiverRecord> receivers;
    std::vector<std::string> goneReceivers;
    std::vector<ThermostatRecord> thermostats;
    std::vector<std::string> goneThermostats;
    std::vector<TvRecord> tvs;
    std::vector<std::string> goneTvs;
    std::vector<EnergyRecord> energy;
    std::vector<WeatherRecord> weather;
    std::vector<std::string> goneWeather;
    std::vector<WeatherSearchRecord> weatherSearches;
    std::vector<ComputerRecord> computers;
    std::vector<std::string> goneComputers;
    std::vector<TimerRecord> timers;
    std::vector<std::string> goneTimers;
    std::vector<LightGroupRecord> groups;
    std::vector<std::string> goneGroups;
    std::vector<HoldRecord> holds;
    std::vector<EnergyHistoryRecord> energyHistory;
    std::vector<std::string> goneHolds;
    std::vector<ModelRecord> models;
    std::vector<AvLinkRecord> avLinks;
    std::vector<std::string> goneAvLinks;
    std::vector<WatchRecord> watches;
    std::vector<std::string> goneWatches;
    std::vector<HubSettingRecord> settings;
    std::vector<std::string> goneSettings;

    bool empty() const
    {
        return devices.empty() && goneDevices.empty() && rooms.empty() && goneRooms.empty() && states.empty()
               && targets.empty() && places.empty() && schedules.empty() && goneSchedules.empty() && scenes.empty()
               && goneScenes.empty() && receivers.empty() && goneReceivers.empty() && thermostats.empty()
               && goneThermostats.empty() && tvs.empty() && goneTvs.empty() && energy.empty() && weather.empty()
               && goneWeather.empty() && weatherSearches.empty() && computers.empty() && goneComputers.empty()
               && timers.empty() && goneTimers.empty() && groups.empty() && goneGroups.empty() && holds.empty() && energyHistory.empty()
               && goneHolds.empty() && models.empty() && avLinks.empty() && goneAvLinks.empty() && watches.empty()
               && goneWatches.empty() && settings.empty() && goneSettings.empty();
    }
};

class Bus
{
public:
    struct Options
    {
        int32_t domain = 157;
        std::string participant = "lumen";
        // The hub's address, for a hub multicast doesn't reach.
        std::vector<std::string> peers;
        // Where to write the participant QoS with the announce list: this host, the multicast group
        // and `peers` (Nexus reads QoS from a file). Empty: multicast only.
        std::string qosFile;
        // DDS Security: the directory with this device's identity and the home's signed documents
        // (ca_cert.pem, identity_cert.pem, identity_key.pem, governance.p7s, permissions.p7s), made by
        // lumen-server's packaging/security/make-home-security.sh. Empty: the domain is open. Set, Lumen
        // joins with it or not at all (and needs qosFile).
        std::string security;
        // The security plugin library's file, for an app that carries its own. Empty: the installed one.
        std::string securityPlugin;
        // Away from home: a Nexus Relay's public address and UDP port. Set, Lumen turns on Nexus's WAN transport
        // (which gets through the router this device is behind) and names the relay as a peer; `domain` is then
        // the one the relay carries the home's topics to. Needs qosFile. Empty: none.
        std::string relay;
        int32_t relayPort = 0;
        // How often the discovery (SEDP) writers repeat, which paces the repair of a lost endpoint
        // announcement; and the participant lease, announced three times in each. 0: Nexus's default
        // (3 s and 100 s). Both need qosFile.
        int32_t discoveryHeartbeatMs = 0;
        int32_t leaseS = 0;
    };

    // Whether this build has Nexus.
    static bool available();

    Bus();
    ~Bus();
    Bus(const Bus &) = delete;
    Bus &operator=(const Bus &) = delete;

    // Called on a Nexus thread when data arrives or the hub comes or goes. Set before open().
    std::function<void()> onActivity;

    bool open(const Options &options, std::string *error);
    void close();
    bool isOpen() const;

    // The hub is on the bus: something reads the command topic.
    bool hubPresent() const;
    // The hub keeps scenes: something reads the scene command topic (a hub before scenes doesn't).
    bool hubKeepsScenes() const;
    // The hub is vouching for its lights: no writer of the light state topic has lost its liveliness.
    // The hub asserts it from its main loop (MANUAL_BY_TOPIC), so a hub that stops, hangs or drops off
    // the network goes quiet within its lease. The persistence service's writer is always live.
    bool hubLightsLive() const;

    Updates take();
    bool send(const Command &command);
    // Add or change a schedule (by id), or remove it; set the home's place. The hub's answer is the
    // Schedule and Place topics.
    bool sendSchedule(const std::string &client, const ScheduleRecord &schedule, bool remove);
    bool sendPlace(const std::string &client, const PlaceRecord &place);
    // Capture (the lights in `rooms`, Room.ids; none: every room), capture again, put whole, remove
    // or apply a scene. The hub's answer is the Scene topic.
    bool sendScene(const std::string &client, SceneAction action, const SceneRecord &scene,
                   const std::vector<std::string> &rooms = {});
    // Ask a receiver for something: `on` for power and mute, `value` for volume (tenths) and steps
    // (+1, -1), `text` for an input's code or a sound mode. Its answer is the AvReceiver topic.
    bool sendAv(const std::string &client, const std::string &receiverId, AvAction action, bool on, int32_t value,
                const std::string &text);
    // Ask a thermostat for something: a target (°C), a heat-cool range, a mode, or eco. Its answer is
    // the Thermostat topic.
    bool sendThermostat(const std::string &client, const std::string &thermostatId, ThermostatAction action,
                        float target, float low, float high, ThermostatMode mode, bool eco);
    // Ask a TV for something: `on` for power, `text` for a key, an app's id or an input. Its answer
    // is the Tv topic.
    bool sendTv(const std::string &client, const std::string &tvId, TvAction action, bool on, const std::string &text);
    // Add an area (a found place), remove or move one (`id`, to `order`), or search for places
    // called `text`. The hub's answer is the Weather and WeatherSearch topics.
    bool sendWeather(const std::string &client, WeatherAction action, const std::string &id,
                     const WeatherFoundRecord &place, int32_t order, const std::string &text);
    // Forget a computer: no longer one of the home's. The hub's answer is the Computer topic.
    bool sendForgetComputer(const std::string &client, const std::string &id);
    // Set a timer (`label`, `durationMs`), or pause, resume, add `durationMs` to, cancel or dismiss
    // one (`id`). The hub's answer is the Timer topic.
    bool sendTimer(const std::string &client, TimerAction action, const std::string &id, const std::string &label,
                   int64_t durationMs);
    // Add or replace a light group whole, remove one, or switch one on or off (`group.id`). The
    // hub's answer is the LightGroup and LightHold topics.
    bool sendGroup(const std::string &client, GroupAction action, const LightGroupRecord &group);
    // About to apply a scene (the hub notes its lights first), or turn a scene or group off.
    bool sendHold(const std::string &client, HoldAction action, const std::string &kind, const std::string &sourceId);
    // Add or replace an AV link whole, or remove one (`link.id`). The hub's answer is the AvLink topic.
    bool sendAvLink(const std::string &client, AvLinkAction action, const AvLinkRecord &link);
    // Ask a watch for something: on, off, a volume, a step (+1 or -1), mute, or a key. The hub's
    // answer is the Watch topic, worked out from its parts.
    bool sendWatch(const std::string &client, const std::string &watchId, WatchAction action, float volume, int32_t step,
                   bool mute, const std::string &key);
    // Change one of the hub's settings: `number` or `text`, as its kind. The hub's answer is the
    // HubSetting topic (with `error` set when it refused).
    bool sendSetting(const std::string &client, const std::string &name, double number, const std::string &text);

private:
    struct Impl;
    std::unique_ptr<Impl> m;
};

} // namespace lumen::hub
