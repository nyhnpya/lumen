#include "HubBus.h"

#include "databus/databus.hpp"
#include "home.h"   // generated from home.idl by nexus-gen

#include <algorithm>
#if defined(LUMEN_STATIC_SECURITY)
#include "dds/security/plugin_suite.h"
#endif
#include <atomic>
#include <cstdio>
#include <fstream>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#define LUMEN_IOS TARGET_OS_IOS
#else
#define LUMEN_IOS 0
#endif
#include <memory>

DATABUS_TYPE_NS(home, Device, id);
DATABUS_TYPE_NS(home, Room, id);
DATABUS_TYPE_NS(home, LightState, device_id);
DATABUS_TYPE_NS(home, LightTarget, device_id);
DATABUS_TYPE_NS(home, LightCommand);
DATABUS_TYPE_NS(home, Place, home_id);
DATABUS_TYPE_NS(home, Schedule, id);
DATABUS_TYPE_NS(home, ScheduleCommand);
DATABUS_TYPE_NS(home, PlaceCommand);
DATABUS_TYPE_NS(home, Scene, id);
DATABUS_TYPE_NS(home, SceneCommand);
DATABUS_TYPE_NS(home, AvReceiver, id);
DATABUS_TYPE_NS(home, AvCommand);
DATABUS_TYPE_NS(home, Thermostat, id);
DATABUS_TYPE_NS(home, ThermostatCommand);
DATABUS_TYPE_NS(home, Tv, id);
DATABUS_TYPE_NS(home, TvCommand);
DATABUS_TYPE_NS(home, EnergySummary, home_id);
DATABUS_TYPE_NS(home, Weather, id);
DATABUS_TYPE_NS(home, WeatherCommand);
DATABUS_TYPE_NS(home, WeatherSearch, client);
DATABUS_TYPE_NS(home, Computer, id);
DATABUS_TYPE_NS(home, ModelInfo, id);
DATABUS_TYPE_NS(home, ComputerCommand);
DATABUS_TYPE_NS(home, Timer, id);
DATABUS_TYPE_NS(home, TimerCommand);
DATABUS_TYPE_NS(home, LightGroup, id);
DATABUS_TYPE_NS(home, LightGroupCommand);
DATABUS_TYPE_NS(home, AvLink, id);
DATABUS_TYPE_NS(home, AvLinkCommand);
DATABUS_TYPE_NS(home, Watch, id);
DATABUS_TYPE_NS(home, WatchCommand);
DATABUS_TYPE_NS(home, LightHold, id);
DATABUS_TYPE_NS(home, LightHoldCommand);
DATABUS_TYPE_NS(home, EnergyHistory, range);
DATABUS_TYPE_NS(home, HubSetting, name);
DATABUS_TYPE_NS(home, HubSettingCommand);

namespace lumen::hub {

namespace {

const char *const kProfile = "Lumen::Hub";

template <size_t N>
void copyText(char (&to)[N], const std::string &from)
{
    std::snprintf(to, N, "%s", from.c_str());
}

#if defined(LUMEN_STATIC_SECURITY)
} // namespace
// The DDS Security plugins linked in (iOS loads no library at run time): their factory, registered as the suite a
// participant asks for, "builtin", before the first one joins.
extern "C" DDS::Security::PluginSuiteFactory *nexus_security_plugin_suite_factory();
namespace {
bool registerSecurity(std::string *error)
{
    static const bool registered = [] {
        DDS::Security::PluginSuiteFactory *const factory = nexus_security_plugin_suite_factory();
        return factory != nullptr
               && DDS::Security::register_plugin_suite(DDS::Security::BUILTIN_PLUGIN_SUITE_NAME, factory) == DDS::RETCODE_OK;
    }();
    if (!registered)
        *error = "DDS Security: the plugins linked in couldn't be registered";
    return registered;
}
#endif

const char *const kSecurityFiles[] = { "ca_cert.pem", "identity_cert.pem", "identity_key.pem", "governance.p7s",
                                       "permissions.p7s" };

// Whether every DDS Security file in `dir` can be read; `why` names the first that can't.
bool securityFilesOk(const std::string &dir, std::string *why)
{
    for (const char *name : kSecurityFiles) {
        const std::string path = dir + "/" + name;
        if (!std::ifstream(path).good()) {
            *why = "DDS Security: can't read " + path;
            return false;
        }
    }
    return true;
}

// The participant's DDS Security: the built-in plugins, this device's identity, the home's documents.
void writeSecurity(std::ofstream &out, const std::string &dir, const std::string &plugin)
{
    const auto element = [&out](const char *name, const std::string &value) {
        out << "            <element><name>" << name << "</name><value>" << value << "</value></element>\n";
    };
    out << "        <property>\n"
           "          <value>\n";
    element("com.federateddesigns.nexus.security.plugin_suite", "builtin");
    if (!plugin.empty()) {
        element("com.federateddesigns.nexus.security.plugin_library", plugin);
        element("com.federateddesigns.nexus.security.plugin_create_function", "nexus_security_plugin_suite_factory");
    }
    element("dds.sec.auth.identity_ca", "file:" + dir + "/ca_cert.pem");
    element("dds.sec.auth.identity_certificate", "file:" + dir + "/identity_cert.pem");
    element("dds.sec.auth.private_key", "file:" + dir + "/identity_key.pem");
    element("dds.sec.access.permissions_ca", "file:" + dir + "/ca_cert.pem");
    element("dds.sec.access.governance", "file:" + dir + "/governance.p7s");
    element("dds.sec.access.permissions", "file:" + dir + "/permissions.p7s");
    out << "          </value>\n"
           "        </property>\n";
}

// The participant QoS that names where Lumen announces itself: this host, the multicast group, and
// the hub's address; and its DDS Security when `security` names a directory.
// A QoS Duration_t element: whole seconds and the nanoseconds left over.
std::string duration(const char *name, int64_t ms)
{
    return std::string("          <") + name + "><sec>" + std::to_string(ms / 1000) + "</sec><nanosec>"
           + std::to_string((ms % 1000) * 1000000) + "</nanosec></" + name + ">\n";
}

bool writeQos(const std::string &path, const std::vector<std::string> &peers, const std::string &relay,
              int32_t relayPort, const std::string &security, const std::string &securityPlugin,
              int32_t discoveryHeartbeatMs, int32_t leaseS)
{
    std::ofstream out(path, std::ios::trunc);
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
           "<dds xmlns=\"http://www.omg.org/spec/DDS-XML\">\n"
           "  <qos_library name=\"Lumen\">\n"
           "    <qos_profile name=\"Hub\">\n"
           "      <domain_participant_qos>\n"
           "        <discovery>\n"
           "          <initial_peers>\n";
    if (!relay.empty()) {
        // A Nexus Relay outside this network, reached at its public address and port over the WAN transport, is
        // the only peer: away from home nothing answers on this host or the multicast group.
        out << "            <peer><transport>udpv4_wan</transport><address>" << relay << "</address><port>"
            << relayPort << "</port></peer>\n";
    } else {
        out << "            <peer><address>127.0.0.1</address></peer>\n";
#if !LUMEN_IOS
        // On the iPad only with Apple's multicast entitlement; without it the hub's address is enough (the
        // hub answers a new peer directly).
        out << "            <peer><address>239.255.0.1</address></peer>\n";
#endif
        for (const std::string &peer : peers)
            out << "            <peer><address>" << peer << "</address></peer>\n";
    }
    out << "          </initial_peers>\n";
    // Nexus repairs a lost endpoint announcement only on its SEDP heartbeat (3 s by default). With DDS Security
    // the first of them often arrive before the keys to read them and are dropped, so that period is most of
    // the wait to find the hub.
    if (discoveryHeartbeatMs > 0)
        out << duration("sedp_announcement_period", discoveryHeartbeatMs);
    // The hub keeps sending to a participant until its lease runs out (100 s by default), on Wi-Fi it needs;
    // the SPDP announcement must come more often than the lease, so three times in each.
    if (leaseS > 0) {
        out << duration("lease_duration", int64_t(leaseS) * 1000);
        out << duration("announcement_period", int64_t(leaseS) * 1000 / 3);
    }
    out << "        </discovery>\n"
           // Not 169.254.x (a cable to a Mac, or a missing DHCP lease) or 192.0.0.x (an iPhone's IPv4 over
           // IPv6-only cellular): Nexus can list either first, and peers send discovery to the first, where
           // it's lost (nexus_dds#487).
           "        <transport>\n"
           "          <ignored_interfaces><interface>169.254.</interface><interface>192.0.0.</interface>"
           "</ignored_interfaces>\n";
    if (!relay.empty())
        out << "          <udpv4_wan>true</udpv4_wan>\n";
    out << "        </transport>\n";
    if (!security.empty())
        writeSecurity(out, security, securityPlugin);
    out << "      </domain_participant_qos>\n"
           "    </qos_profile>\n"
           "  </qos_library>\n"
           "</dds>\n";
    return bool(out);
}

DeviceRecord toRecord(const home::Device &s)
{
    return { s.id, s.name, s.room_id, s.spec_id, s.hardware_id, s.firmware, s.address, s.first_seen, s.last_seen };
}

RoomRecord toRecord(const home::Room &s)
{
    return { s.id, s.name };
}

StateRecord toRecord(const home::LightState &s)
{
    const Reachability r = s.reachability == home::REACHABLE        ? Reachability::Reachable
                           : s.reachability == home::NOT_RESPONDING ? Reachability::NotResponding
                                                                     : Reachability::NotSeen;
    return { s.device_id, r, s.on, s.brightness, s.hue, s.saturation, s.kelvin, s.reported_at };
}

TargetRecord toRecord(const home::LightTarget &s)
{
    return { s.device_id, s.power_pending, s.on, s.color_pending, s.brightness, s.hue, s.saturation,
             s.kelvin, s.last_failure, s.requested_at };
}

PlaceRecord toRecord(const home::Place &s)
{
    return { s.known, s.latitude, s.longitude, s.time_zone, s.label, s.sunrise, s.sunset, s.dawn, s.dusk };
}

WhenRecord toRecord(const home::When &w)
{
    return { int32_t(w.kind), w.minutes };
}

home::When toWhen(const WhenRecord &w)
{
    home::When out;
    out.kind = static_cast<home::WhenKind>(std::clamp(w.kind, 0, 4));
    out.minutes = w.minutes;
    return out;
}

ScheduleRecord toRecord(const home::Schedule &s)
{
    ScheduleRecord r;
    r.id = s.id;
    r.name = s.name;
    r.enabled = s.enabled;
    r.days = s.days;
    r.at = toRecord(s.at);
    r.turnOn = s.turn_on;
    r.setBrightness = s.set_brightness;
    r.brightness = s.brightness;
    r.setHue = s.set_hue;
    r.hue = s.hue;
    r.setSaturation = s.set_saturation;
    r.saturation = s.saturation;
    r.setKelvin = s.set_kelvin;
    r.kelvin = s.kelvin;
    r.fadeMs = s.fade_ms;
    for (int32_t i = 0; i < s.targets.length; ++i)
        r.targets.emplace_back(s.targets[i]);
    r.offAfterMinutes = s.off_after_minutes;
    r.hasOffAt = s.has_off_at;
    r.offAt = toRecord(s.off_at);
    r.nextOn = s.next_on;
    r.nextOff = s.next_off;
    r.lastRun = s.last_run;
    return r;
}

SceneRecord toRecord(const home::Scene &s)
{
    SceneRecord r;
    r.id = s.id;
    r.name = s.name;
    r.fadeMs = s.fade_ms;
    for (uint32_t i = 0; i < s.lights.length; ++i) {
        const home::SceneLight &l = s.lights[i];
        r.lights.push_back({ l.device_id, l.label, l.room, l.fields, l.on, l.hue, l.saturation, l.brightness, l.kelvin });
    }
    r.created = s.created;
    r.modified = s.modified;
    return r;
}

AvReceiverRecord toRecord(const home::AvReceiver &s)
{
    AvReceiverRecord r;
    r.id = s.id;
    r.name = s.name;
    r.address = s.address;
    r.connected = s.connected;
    r.power = s.power;
    r.volume = s.volume;
    r.maxVolume = s.max_volume;
    r.mute = s.mute;
    r.input = s.input;
    r.soundMode = s.sound_mode;
    for (uint32_t i = 0; i < s.sources.length; ++i)
        r.sources.push_back({ s.sources[i].code, s.sources[i].name });
    r.updated = s.updated;
    return r;
}

ThermostatRecord toRecord(const home::Thermostat &s)
{
    ThermostatRecord r;
    r.id = s.id;
    r.name = s.name;
    r.online = s.online;
    r.temperature = s.temperature;
    r.humidity = s.humidity;
    r.target = s.target;
    r.targetLow = s.target_low;
    r.targetHigh = s.target_high;
    r.mode = static_cast<ThermostatMode>(s.mode);
    r.eco = s.eco;
    r.heating = s.heating;
    r.cooling = s.cooling;
    r.canHeat = s.can_heat;
    r.canCool = s.can_cool;
    r.scale = s.scale;
    r.updated = s.updated;
    return r;
}

TvRecord toRecord(const home::Tv &s)
{
    TvRecord r;
    r.id = s.id;
    r.kind = s.kind;
    r.name = s.name;
    r.model = s.model;
    r.address = s.address;
    r.pairing = static_cast<TvPairing>(s.pairing);
    r.waitingForPin = s.waiting_for_pin;
    r.error = s.error;
    r.connected = s.connected;
    r.power = static_cast<TvPower>(s.power);
    r.canWake = s.can_wake;
    for (uint32_t i = 0; i < s.apps.length; ++i)
        r.apps.push_back({ s.apps.data[i].id, s.apps.data[i].name });
    r.app = s.app;
    r.updated = s.updated;
    return r;
}

EnergyRecord toRecord(const home::EnergySummary &s)
{
    EnergyRecord r;
    r.watts = s.watts;
    r.todayWh = s.today_wh;
    r.monthWh = s.month_wh;
    for (uint32_t i = 0; i < s.devices.length; ++i) {
        const home::EnergyUse &d = s.devices.data[i];
        r.devices.push_back({ d.id, d.name, d.kind, d.watts, d.today_wh, d.month_wh });
    }
    for (uint32_t i = 0; i < s.months.length; ++i)
        r.months.push_back({ s.months.data[i].month, s.months.data[i].wh });
    r.updated = s.updated;
    return r;
}

WeatherRecord toRecord(const home::Weather &s)
{
    WeatherRecord r;
    r.id = s.id;
    r.name = s.name;
    r.region = s.region;
    r.latitude = s.latitude;
    r.longitude = s.longitude;
    r.timeZone = s.time_zone;
    r.order = s.order;
    r.isHome = s.is_home;
    r.unit = s.unit;
    r.temperature = s.temperature;
    r.feelsLike = s.feels_like;
    r.humidity = s.humidity;
    r.windSpeed = s.wind_speed;
    r.windDirection = s.wind_direction;
    r.code = s.code;
    r.isDay = s.is_day;
    r.utcOffset = s.utc_offset;
    for (uint32_t i = 0; i < s.hours.length; ++i) {
        const home::WeatherHour &h = s.hours.data[i];
        r.hours.push_back({ h.time, h.temperature, h.code, h.precip_chance });
    }
    for (uint32_t i = 0; i < s.days.length; ++i) {
        const home::WeatherDay &d = s.days.data[i];
        r.days.push_back({ d.date, d.high, d.low, d.code, d.precip_chance, d.sunrise, d.sunset });
    }
    r.updated = s.updated;
    r.error = s.error;
    return r;
}

ComputerRecord toRecord(const home::Computer &s)
{
    ComputerRecord r;
    r.id = s.id;
    r.name = s.name;
    r.model = s.model;
    r.os = s.os;
    r.address = s.address;
    r.version = s.version;
    r.watts = s.watts;
    r.measured = s.measured;
    r.source = s.source;
    r.cpuPercent = s.cpu_percent;
    r.hasTemperature = s.has_temperature;
    r.temperatureC = s.temperature_c;
    r.uptimeS = s.uptime_s;
    r.reportMs = s.report_ms;
    r.present = s.present;
    r.firstSeen = s.first_seen;
    r.lastSeen = s.last_seen;
    return r;
}

TimerRecord toRecord(const home::Timer &s)
{
    TimerRecord r;
    r.id = s.id;
    r.label = s.label;
    r.state = static_cast<TimerState>(s.state);
    r.durationMs = s.duration_ms;
    r.endsAt = s.ends_at;
    r.remainingMs = s.remaining_ms;
    r.rangAt = s.rang_at;
    r.createdBy = s.created_by;
    r.created = s.created;
    return r;
}

HubSettingRecord toRecord(const home::HubSetting &s)
{
    HubSettingRecord r;
    r.name = s.name;
    r.kind = static_cast<HubSettingKind>(s.kind);
    r.number = s.number;
    r.text = s.text;
    r.group = s.group;
    r.label = s.label;
    r.unit = s.unit;
    r.min = s.min;
    r.max = s.max;
    r.step = s.step;
    r.defaultNumber = s.default_number;
    r.defaultText = s.default_text;
    r.choices = s.choices;
    r.help = s.help;
    r.applies = static_cast<HubSettingApplies>(s.applies);
    r.order = s.order;
    r.error = s.error;
    r.updated = s.updated;
    return r;
}

AvLinkRecord toRecord(const home::AvLink &s)
{
    AvLinkRecord r;
    r.id = s.id;
    r.from = s.from_device;
    r.fromPort = s.from_port;
    r.to = s.to_device;
    r.toInput = s.to_input;
    r.signal = s.signal;
    return r;
}

WatchRecord toRecord(const home::Watch &s)
{
    WatchRecord r;
    r.id = s.id;
    r.name = s.name;
    r.source = s.source;
    r.screen = s.screen;
    r.sound = s.sound;
    r.state = s.state;
    for (uint32_t i = 0; i < s.parts.length; ++i) {
        const home::WatchPart &p = s.parts[i];
        WatchPartRecord part;
        part.device = p.device;
        part.name = p.name;
        part.role = p.role;
        part.kind = p.kind;
        part.input = p.input;
        part.ready = p.ready;
        part.state = p.state;
        r.parts.push_back(part);
    }
    r.volumeKnown = s.volume_known;
    r.volume = s.volume;
    r.maxVolume = s.max_volume;
    r.muted = s.muted;
    return r;
}

LightGroupRecord toRecord(const home::LightGroup &s)
{
    LightGroupRecord r;
    r.id = s.id;
    r.name = s.name;
    for (uint32_t i = 0; i < s.lights.length; ++i)
        r.lights.emplace_back(s.lights[i]);
    r.created = s.created;
    r.modified = s.modified;
    return r;
}

EnergyHistoryRecord toRecord(const home::EnergyHistory &s)
{
    EnergyHistoryRecord r;
    r.range = s.range;
    r.by = s.by;
    for (uint32_t i = 0; i < s.periods.length; ++i) {
        const home::EnergyPeriod &p = s.periods[i];
        EnergyPeriodRecord out;
        out.start = p.start;
        out.wh = p.wh;
        for (uint32_t k = 0; k < p.kinds.length; ++k)
            out.kinds.emplace_back(std::string(p.kinds[k].kind), double(p.kinds[k].wh));
        r.periods.push_back(std::move(out));
    }
    r.updated = s.updated;
    return r;
}

HoldRecord toRecord(const home::LightHold &s)
{
    HoldRecord r;
    r.id = s.id;
    r.kind = s.kind;
    r.sourceId = s.source_id;
    r.name = s.name;
    for (uint32_t i = 0; i < s.lights.length; ++i)
        r.lights.emplace_back(s.lights[i]);
    r.since = s.since;
    return r;
}

WeatherSearchRecord toRecord(const home::WeatherSearch &s)
{
    WeatherSearchRecord r;
    r.client = s.client;
    r.text = s.text;
    for (uint32_t i = 0; i < s.results.length; ++i) {
        const home::WeatherFound &f = s.results.data[i];
        r.results.push_back({ f.name, f.region, f.latitude, f.longitude, f.time_zone });
    }
    r.busy = s.busy;
    r.error = s.error;
    r.updated = s.updated;
    return r;
}

home::Scene toSample(const SceneRecord &r)
{
    home::Scene s;
    copyText(s.id, r.id);
    copyText(s.name, r.name);
    s.fade_ms = r.fadeMs;
    s.lights.length = uint32_t(std::min<size_t>(r.lights.size(), 128));
    for (uint32_t i = 0; i < s.lights.length; ++i) {
        const SceneLightRecord &l = r.lights[i];
        home::SceneLight &out = s.lights.data[i];
        copyText(out.device_id, l.deviceId);
        copyText(out.label, l.label);
        copyText(out.room, l.room);
        out.fields = l.fields;
        out.on = l.on;
        out.hue = l.hue;
        out.saturation = l.saturation;
        out.brightness = l.brightness;
        out.kelvin = l.kelvin;
    }
    s.created = r.created;
    s.modified = r.modified;
    return s;
}

home::Schedule toSample(const ScheduleRecord &r)
{
    home::Schedule s;
    copyText(s.id, r.id);
    copyText(s.name, r.name);
    s.enabled = r.enabled;
    s.days = r.days;
    s.at = toWhen(r.at);
    s.turn_on = r.turnOn;
    s.set_brightness = r.setBrightness;
    s.brightness = r.brightness;
    s.set_hue = r.setHue;
    s.hue = r.hue;
    s.set_saturation = r.setSaturation;
    s.saturation = r.saturation;
    s.set_kelvin = r.setKelvin;
    s.kelvin = r.kelvin;
    s.fade_ms = r.fadeMs;
    s.targets.length = int32_t(std::min<size_t>(r.targets.size(), 32));
    for (int32_t i = 0; i < s.targets.length; ++i)
        copyText(s.targets.data[i], r.targets[size_t(i)]);
    s.off_after_minutes = r.offAfterMinutes;
    s.has_off_at = r.hasOffAt;
    s.off_at = toWhen(r.offAt);
    return s;
}

} // namespace

struct Bus::Impl
{
    explicit Impl(const databus::domain &where)
        : devices(databus::observer, "home_device", databus::intent::state, where)
        , rooms(databus::observer, "home_room", databus::intent::state, where)
        , states(databus::observer, "home_light_state", databus::intent::state, where)
        , targets(databus::observer, "home_light_target", databus::intent::state, where)
        , commands(databus::writer, "home_light_command", databus::intent::event, where)
        , places(databus::observer, "home_place", databus::intent::state, where)
        , schedules(databus::observer, "home_schedule", databus::intent::state, where)
        , scheduleCommands(databus::writer, "home_schedule_command", databus::intent::event, where)
        , placeCommands(databus::writer, "home_place_command", databus::intent::event, where)
        , scenes(databus::observer, "home_scene", databus::intent::state, where)
        , sceneCommands(databus::writer, "home_scene_command", databus::intent::event, where)
        , receivers(databus::observer, "home_av_receiver", databus::intent::state, where)
        , avCommands(databus::writer, "home_av_command", databus::intent::event, where)
        , thermostats(databus::observer, "home_thermostat", databus::intent::state, where)
        , thermostatCommands(databus::writer, "home_thermostat_command", databus::intent::event, where)
        , tvs(databus::observer, "home_tv", databus::intent::state, where)
        , tvCommands(databus::writer, "home_tv_command", databus::intent::event, where)
        , energy(databus::observer, "home_energy", databus::intent::state, where)
        , weather(databus::observer, "home_weather", databus::intent::state, where)
        , weatherSearches(databus::observer, "home_weather_search", databus::intent::state, where)
        , weatherCommands(databus::writer, "home_weather_command", databus::intent::event, where)
        , computers(databus::observer, "home_computer", databus::intent::state, where)
        , models(databus::observer, "home_model", databus::intent::state, where)
        , computerCommands(databus::writer, "home_computer_command", databus::intent::event, where)
        , timers(databus::observer, "home_timer", databus::intent::state, where)
        , timerCommands(databus::writer, "home_timer_command", databus::intent::event, where)
        , groups(databus::observer, "home_light_group", databus::intent::state, where)
        , groupCommands(databus::writer, "home_light_group_command", databus::intent::event, where)
        , holds(databus::observer, "home_light_hold", databus::intent::state, where)
        , holdCommands(databus::writer, "home_light_hold_command", databus::intent::event, where)
        , energyHistory(databus::observer, "home_energy_history", databus::intent::state, where)
        , avLinks(databus::observer, "home_av_link", databus::intent::state, where)
        , avLinkCommands(databus::writer, "home_av_link_command", databus::intent::event, where)
        , watches(databus::observer, "home_watch", databus::intent::state, where)
        , watchCommands(databus::writer, "home_watch_command", databus::intent::event, where)
        , settings(databus::observer, "home_hub_setting", databus::intent::state, where)
        , settingCommands(databus::writer, "home_hub_setting_command", databus::intent::event, where)
    {
    }

    databus::topic<home::Device> devices;
    databus::topic<home::Room> rooms;
    databus::topic<home::LightState> states;
    databus::topic<home::LightTarget> targets;
    databus::topic<home::LightCommand> commands;
    databus::topic<home::Place> places;
    databus::topic<home::Schedule> schedules;
    databus::topic<home::ScheduleCommand> scheduleCommands;
    databus::topic<home::PlaceCommand> placeCommands;
    databus::topic<home::Scene> scenes;
    databus::topic<home::SceneCommand> sceneCommands;
    databus::topic<home::AvReceiver> receivers;
    databus::topic<home::AvCommand> avCommands;
    databus::topic<home::Thermostat> thermostats;
    databus::topic<home::ThermostatCommand> thermostatCommands;
    databus::topic<home::Tv> tvs;
    databus::topic<home::TvCommand> tvCommands;
    databus::topic<home::EnergySummary> energy;
    databus::topic<home::Weather> weather;
    databus::topic<home::WeatherSearch> weatherSearches;
    databus::topic<home::WeatherCommand> weatherCommands;
    databus::topic<home::Computer> computers;
    databus::topic<home::ModelInfo> models;
    databus::topic<home::ComputerCommand> computerCommands;
    databus::topic<home::Timer> timers;
    databus::topic<home::TimerCommand> timerCommands;
    databus::topic<home::LightGroup> groups;
    databus::topic<home::LightGroupCommand> groupCommands;
    databus::topic<home::LightHold> holds;
    databus::topic<home::LightHoldCommand> holdCommands;
    databus::topic<home::EnergyHistory> energyHistory;
    databus::topic<home::AvLink> avLinks;
    databus::topic<home::AvLinkCommand> avLinkCommands;
    databus::topic<home::Watch> watches;
    databus::topic<home::WatchCommand> watchCommands;
    databus::topic<home::HubSetting> settings;
    databus::topic<home::HubSettingCommand> settingCommands;
    std::atomic<int32_t> hubReaders{ 0 };
    std::atomic<int32_t> sceneReaders{ 0 };
    std::atomic<int32_t> lightWritersNotAlive{ 0 };
};

bool Bus::available()
{
    return true;
}

Bus::Bus() = default;

Bus::~Bus()
{
    close();
}

bool Bus::open(const Options &o, std::string *error)
{
    close();

    const databus::domain where = databus::domain(o.domain).participant(o.participant);
    m = std::make_unique<Impl>(where);

    // The first topic to join creates the participant, with the participant QoS from its profile:
    // that's where the peers go. Endpoints have no section in the profile, so their QoS stays the
    // code's below. Without a file, Nexus's default: multicast only.
#if defined(LUMEN_STATIC_SECURITY)
    if (!o.security.empty() && !registerSecurity(error)) {
        m.reset();
        return false;
    }
#endif
    if (!o.security.empty() && !securityFilesOk(o.security, error)) {
        m.reset();   // never on the domain with less than was asked for
        return false;
    }
    if (!o.qosFile.empty()) {
        if (!writeQos(o.qosFile, o.peers, o.relay, o.relayPort, o.security, o.securityPlugin,
                      o.discoveryHeartbeatMs, o.leaseS)
            || !m->devices.load_config(o.qosFile.c_str(), kProfile).ok()) {
            *error = "can't write the hub's peer list to " + o.qosFile;
            m.reset();
            return false;
        }
    }

    // What's there already: the configuration from the persistence service and the hub (PERSISTENT),
    // the state from the hub (TRANSIENT_LOCAL, model 2.5). A TRANSIENT_LOCAL reader matches both; a
    // PERSISTENT one would miss the hub's state.
    const auto stored = [this](auto &topic) {
        topic.guarantees.transient_local();
        topic.history_depth(2);   // the data, and a notification without data after it
        topic.watch.on_data_available = [this] {
            if (onActivity)
                onActivity();
        };
    };
    stored(m->devices);
    stored(m->rooms);
    stored(m->states);
    // Liveliness isn't asked for (any kind and lease matches, the persistence service's included):
    // it's watched. The hub's writer offers MANUAL_BY_TOPIC, and a reader learns from that writer's
    // own lease when it has gone quiet.
    m->states.watch.on_liveliness_changed = [impl = m.get(), this](const databus::liveliness_status &s) {
        impl->lightWritersNotAlive.store(s.not_alive_count);
        if (onActivity)
            onActivity();
    };
    stored(m->targets);
    stored(m->places);
    stored(m->schedules);
    stored(m->scenes);
    stored(m->receivers);
    stored(m->thermostats);
    stored(m->tvs);
    // Energy and weather: state, the newest of each from the hub.
    stored(m->energy);
    stored(m->weather);
    // The home's computers: each one's last report, from the hub.
    stored(m->computers);
    // Timers, while each is set (model 2.1).
    stored(m->timers);
    // Light groups, kept like scenes (model 2.2).
    stored(m->groups);
    stored(m->holds);
    stored(m->energyHistory);
    // The AV wiring (engineering) and the watches (operational), kept the same way (model 2.3).
    stored(m->avLinks);
    stored(m->watches);
    // Which version of the data model the hub speaks.
    stored(m->models);
    // The hub's own settings (model 2.6), kept like the rest of its configuration.
    stored(m->settings);
    // A search is a moment's question: each client's latest while the hub runs (TRANSIENT_LOCAL).
    m->weatherSearches.guarantees.transient_local();
    m->weatherSearches.history_depth(1);
    m->weatherSearches.watch.on_data_available = [this] {
        if (onActivity)
            onActivity();
    };

    // The hub is the one reader of commands: while one is matched, the hub is there.
    Impl *impl = m.get();
    m->commands.watch.on_matched = [this, impl](const databus::match_status &s) {
        impl->hubReaders.store(s.current_count);
        if (onActivity)
            onActivity();
    };
    m->sceneCommands.watch.on_matched = [this, impl](const databus::match_status &s) {
        impl->sceneReaders.store(s.current_count);
        if (onActivity)
            onActivity();
    };

    for (const auto &[name, s] : { std::pair{ "home_device", m->devices.join() }, std::pair{ "home_room", m->rooms.join() },
                                   std::pair{ "home_light_state", m->states.join() },
                                   std::pair{ "home_light_target", m->targets.join() },
                                   std::pair{ "home_light_command", m->commands.join() },
                                   std::pair{ "home_place", m->places.join() },
                                   std::pair{ "home_schedule", m->schedules.join() },
                                   std::pair{ "home_schedule_command", m->scheduleCommands.join() },
                                   std::pair{ "home_place_command", m->placeCommands.join() },
                                   std::pair{ "home_scene", m->scenes.join() },
                                   std::pair{ "home_scene_command", m->sceneCommands.join() },
                                   std::pair{ "home_av_receiver", m->receivers.join() },
                                   std::pair{ "home_av_command", m->avCommands.join() },
                                   std::pair{ "home_thermostat", m->thermostats.join() },
                                   std::pair{ "home_thermostat_command", m->thermostatCommands.join() },
                                   std::pair{ "home_tv", m->tvs.join() },
                                   std::pair{ "home_tv_command", m->tvCommands.join() },
                                   std::pair{ "home_energy", m->energy.join() },
                                   std::pair{ "home_weather", m->weather.join() },
                                   std::pair{ "home_weather_search", m->weatherSearches.join() },
                                   std::pair{ "home_weather_command", m->weatherCommands.join() },
                                   std::pair{ "home_computer", m->computers.join() },
                                   std::pair{ "home_model", m->models.join() },
                                   std::pair{ "home_computer_command", m->computerCommands.join() },
                                   std::pair{ "home_timer", m->timers.join() },
                                   std::pair{ "home_timer_command", m->timerCommands.join() },
                                   std::pair{ "home_light_group", m->groups.join() },
                                   std::pair{ "home_light_group_command", m->groupCommands.join() },
                                   std::pair{ "home_light_hold", m->holds.join() },
                                   std::pair{ "home_light_hold_command", m->holdCommands.join() },
                                   std::pair{ "home_energy_history", m->energyHistory.join() },
                                   std::pair{ "home_av_link", m->avLinks.join() },
                                   std::pair{ "home_av_link_command", m->avLinkCommands.join() },
                                   std::pair{ "home_watch", m->watches.join() },
                                   std::pair{ "home_watch_command", m->watchCommands.join() },
                                   std::pair{ "home_hub_setting", m->settings.join() },
                                   std::pair{ "home_hub_setting_command", m->settingCommands.join() } }) {
        if (!s.ok()) {
            *error = std::string("can't join ") + name + ": " + s.message();
            close();
            return false;
        }
    }
    return true;
}

void Bus::close()
{
    if (m) {
        m.reset();
        databus::shutdown();   // after this, Nexus calls nothing of ours
    }
}

bool Bus::isOpen() const
{
    return bool(m);
}

bool Bus::hubPresent() const
{
    return m && m->hubReaders.load() > 0;
}

bool Bus::hubLightsLive() const
{
    return m && m->lightWritersNotAlive.load() == 0;
}

bool Bus::hubKeepsScenes() const
{
    return m && m->sceneReaders.load() > 0;
}

Updates Bus::take()
{
    Updates u;
    if (!m)
        return u;
    // updates(): what this reader hasn't read yet. A disposed instance is gone (a light forgotten at
    // the hub); one whose writer merely went (the hub restarting) still stands. A notification
    // without data has empty fields, and is skipped.
    for (const auto &row : m->devices.updates()) {
        if (row.is_disposed())
            u.goneDevices.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.devices.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->rooms.updates()) {
        if (row.is_disposed())
            u.goneRooms.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.rooms.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->states.updates()) {
        if (!row.is_disposed() && row.data().device_id[0] != '\0')
            u.states.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->targets.updates()) {
        if (!row.is_disposed() && row.data().device_id[0] != '\0')
            u.targets.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->places.updates()) {
        if (!row.is_disposed() && row.data().home_id[0] != '\0')
            u.places.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->schedules.updates()) {
        if (row.is_disposed())
            u.goneSchedules.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.schedules.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->scenes.updates()) {
        if (row.is_disposed())
            u.goneScenes.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.scenes.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->receivers.updates()) {
        if (row.is_disposed())
            u.goneReceivers.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.receivers.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->thermostats.updates()) {
        if (row.is_disposed())
            u.goneThermostats.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.thermostats.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->tvs.updates()) {
        if (row.is_disposed())
            u.goneTvs.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.tvs.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->energy.updates()) {
        if (!row.is_disposed() && row.data().home_id[0] != '\0')
            u.energy.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->weather.updates()) {
        if (row.is_disposed())
            u.goneWeather.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.weather.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->weatherSearches.updates()) {
        if (!row.is_disposed() && row.data().client[0] != '\0')
            u.weatherSearches.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->computers.updates()) {
        if (row.is_disposed())
            u.goneComputers.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.computers.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->timers.updates()) {
        if (row.is_disposed())
            u.goneTimers.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.timers.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->groups.updates()) {
        if (row.is_disposed())
            u.goneGroups.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.groups.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->holds.updates()) {
        if (row.is_disposed())
            u.goneHolds.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.holds.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->avLinks.updates()) {
        if (row.is_disposed())
            u.goneAvLinks.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.avLinks.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->watches.updates()) {
        if (row.is_disposed())
            u.goneWatches.push_back(row.key());
        else if (row.data().id[0] != '\0')
            u.watches.push_back(toRecord(row.data()));
    }
    // updates() hands back 64 samples at most (databus reads in batches of its sequences' MAX, 2026-12-27),
    // fewer than the hub has settings: read until there are no more.
    for (auto rows = m->settings.updates(); !rows.empty(); rows = m->settings.updates()) {
        for (const auto &row : rows) {
            if (row.is_disposed())
                u.goneSettings.push_back(row.key());
            else if (row.data().name[0] != '\0')
                u.settings.push_back(toRecord(row.data()));
        }
    }
    for (const auto &row : m->energyHistory.updates()) {
        if (!row.is_disposed() && row.data().range[0] != '\0')
            u.energyHistory.push_back(toRecord(row.data()));
    }
    for (const auto &row : m->models.updates()) {
        if (!row.is_disposed() && row.data().id[0] != '\0') {
            ModelRecord r;
            r.major = row.data().major;
            r.minor = row.data().minor;
            r.hubVersion = row.data().hub_version;
            r.updated = row.data().updated;
            u.models.push_back(r);
        }
    }
    return u;
}

bool Bus::send(const Command &c)
{
    if (!m)
        return false;
    home::LightCommand s;
    copyText(s.client, c.client);
    copyText(s.device_id, c.deviceId);
    copyText(s.room_id, c.roomId);
    s.set_power = c.setPower;
    s.on = c.on;
    s.set_brightness = c.setBrightness;
    s.brightness = c.brightness;
    s.set_hue = c.setHue;
    s.hue = c.hue;
    s.set_saturation = c.setSaturation;
    s.saturation = c.saturation;
    s.set_kelvin = c.setKelvin;
    s.kelvin = c.kelvin;
    s.duration_ms = c.durationMs;
    s.sent_at = c.sentAt;
    return m->commands.put(s).ok();
}

bool Bus::sendSchedule(const std::string &client, const ScheduleRecord &schedule, bool remove)
{
    if (!m)
        return false;
    home::ScheduleCommand c;
    copyText(c.client, client);
    c.remove = remove;
    c.schedule = toSample(schedule);
    return m->scheduleCommands.put(c).ok();
}

bool Bus::sendScene(const std::string &client, SceneAction action, const SceneRecord &scene,
                    const std::vector<std::string> &rooms)
{
    if (!m)
        return false;
    auto c = std::make_unique<home::SceneCommand>();   // big: not on the stack
    copyText(c->client, client);
    c->action = static_cast<home::SceneAction>(action);
    c->scene = toSample(scene);
    c->rooms.length = uint32_t(std::min<size_t>(rooms.size(), 32));
    for (uint32_t i = 0; i < c->rooms.length; ++i)
        copyText(c->rooms.data[i], rooms[i]);
    return m->sceneCommands.put(*c).ok();
}

bool Bus::sendAv(const std::string &client, const std::string &receiverId, AvAction action, bool on, int32_t value,
                 const std::string &text)
{
    if (!m)
        return false;
    home::AvCommand c;
    copyText(c.client, client);
    copyText(c.receiver_id, receiverId);
    c.action = static_cast<home::AvAction>(action);
    c.on = on;
    c.value = value;
    copyText(c.text, text);
    return m->avCommands.put(c).ok();
}

bool Bus::sendThermostat(const std::string &client, const std::string &thermostatId, ThermostatAction action,
                         float target, float low, float high, ThermostatMode mode, bool eco)
{
    if (!m)
        return false;
    home::ThermostatCommand c;
    copyText(c.client, client);
    copyText(c.thermostat_id, thermostatId);
    c.action = static_cast<home::ThermostatAction>(action);
    c.target = target;
    c.target_low = low;
    c.target_high = high;
    c.mode = static_cast<home::ThermostatMode>(mode);
    c.eco = eco;
    return m->thermostatCommands.put(c).ok();
}

bool Bus::sendTv(const std::string &client, const std::string &tvId, TvAction action, bool on, const std::string &text)
{
    if (!m)
        return false;
    home::TvCommand c;
    copyText(c.client, client);
    copyText(c.tv_id, tvId);
    c.action = static_cast<home::TvAction>(action);
    c.on = on;
    copyText(c.text, text);
    return m->tvCommands.put(c).ok();
}

bool Bus::sendWeather(const std::string &client, WeatherAction action, const std::string &id,
                      const WeatherFoundRecord &place, int32_t order, const std::string &text)
{
    if (!m)
        return false;
    home::WeatherCommand c;
    copyText(c.client, client);
    c.action = static_cast<home::WeatherAction>(action);
    copyText(c.id, id);
    copyText(c.name, place.name);
    copyText(c.region, place.region);
    c.latitude = place.latitude;
    c.longitude = place.longitude;
    copyText(c.time_zone, place.timeZone);
    c.order = order;
    copyText(c.text, text);
    return m->weatherCommands.put(c).ok();
}

bool Bus::sendForgetComputer(const std::string &client, const std::string &id)
{
    if (!m)
        return false;
    home::ComputerCommand c;
    copyText(c.client, client);
    c.action = home::COMPUTER_FORGET;
    copyText(c.id, id);
    return m->computerCommands.put(c).ok();
}

bool Bus::sendTimer(const std::string &client, TimerAction action, const std::string &id, const std::string &label,
                    int64_t durationMs)
{
    if (!m)
        return false;
    home::TimerCommand c;
    copyText(c.client, client);
    c.action = static_cast<home::TimerAction>(action);
    copyText(c.id, id);
    copyText(c.label, label);
    c.duration_ms = durationMs;
    return m->timerCommands.put(c).ok();
}

bool Bus::sendGroup(const std::string &client, GroupAction action, const LightGroupRecord &group)
{
    if (!m)
        return false;
    auto c = std::make_unique<home::LightGroupCommand>();   // big: not on the stack
    copyText(c->client, client);
    c->action = static_cast<home::LightGroupAction>(action);
    copyText(c->group.id, group.id);
    copyText(c->group.name, group.name);
    c->group.lights.length = 0;
    for (const std::string &light : group.lights) {
        if (c->group.lights.length >= 128)
            break;
        copyText(c->group.lights.data[c->group.lights.length], light);
        c->group.lights.length += 1;
    }
    return m->groupCommands.put(*c).ok();
}

bool Bus::sendSetting(const std::string &client, const std::string &name, double number, const std::string &text)
{
    if (!m)
        return false;
    auto c = std::make_unique<home::HubSettingCommand>();
    copyText(c->client, client);
    copyText(c->name, name);
    c->number = number;
    copyText(c->text, text);
    return m->settingCommands.put(*c).ok();
}

bool Bus::sendAvLink(const std::string &client, AvLinkAction action, const AvLinkRecord &link)
{
    if (!m)
        return false;
    home::AvLinkCommand c{};
    copyText(c.client, client);
    c.action = static_cast<home::AvLinkAction>(action);
    copyText(c.link.id, link.id);
    copyText(c.link.from_device, link.from);
    copyText(c.link.from_port, link.fromPort);
    copyText(c.link.to_device, link.to);
    copyText(c.link.to_input, link.toInput);
    copyText(c.link.signal, link.signal.empty() ? std::string("av") : link.signal);
    return m->avLinkCommands.put(c).ok();
}

bool Bus::sendWatch(const std::string &client, const std::string &watchId, WatchAction action, float volume, int32_t step,
                    bool mute, const std::string &key)
{
    if (!m)
        return false;
    home::WatchCommand c{};
    copyText(c.client, client);
    copyText(c.watch_id, watchId);
    c.action = static_cast<home::WatchAction>(action);
    c.volume = volume;
    c.step = step;
    c.mute = mute;
    copyText(c.key, key);
    return m->watchCommands.put(c).ok();
}

bool Bus::sendHold(const std::string &client, HoldAction action, const std::string &kind, const std::string &sourceId)
{
    if (!m)
        return false;
    home::LightHoldCommand c;
    copyText(c.client, client);
    c.action = static_cast<home::LightHoldAction>(action);
    copyText(c.kind, kind);
    copyText(c.source_id, sourceId);
    return m->holdCommands.put(c).ok();
}

bool Bus::sendPlace(const std::string &client, const PlaceRecord &place)
{
    if (!m)
        return false;
    home::PlaceCommand c;
    copyText(c.client, client);
    copyText(c.place.home_id, "home");
    c.place.known = true;
    c.place.latitude = place.latitude;
    c.place.longitude = place.longitude;
    copyText(c.place.time_zone, place.timeZone);
    copyText(c.place.label, place.label);
    return m->placeCommands.put(c).ok();
}

} // namespace lumen::hub
