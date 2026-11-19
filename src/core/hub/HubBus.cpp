#include "HubBus.h"

#include "databus/databus.hpp"
#include "home.h"   // generated from home.idl by nexus-gen

#include <atomic>
#include <cstdio>
#include <fstream>

DATABUS_TYPE_NS(home, Device, id);
DATABUS_TYPE_NS(home, Room, id);
DATABUS_TYPE_NS(home, LightState, device_id);
DATABUS_TYPE_NS(home, LightTarget, device_id);
DATABUS_TYPE_NS(home, LightCommand);

namespace lumen::hub {

namespace {

const char *const kProfile = "Lumen::Hub";

template <size_t N>
void copyText(char (&to)[N], const std::string &from)
{
    std::snprintf(to, N, "%s", from.c_str());
}

// The participant QoS that names where Lumen announces itself: this host, the multicast group (for
// networks that carry it), the local network's broadcast address (which home Wi-Fi carries when
// it drops DDS multicast, so the hub is found with nothing to set up), and any hub address given.
bool writeQos(const std::string &path, const std::vector<std::string> &peers)
{
    std::ofstream out(path, std::ios::trunc);
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
           "<dds xmlns=\"http://www.omg.org/spec/DDS-XML\">\n"
           "  <qos_library name=\"Lumen\">\n"
           "    <qos_profile name=\"Hub\">\n"
           "      <domain_participant_qos>\n"
           "        <discovery>\n"
           "          <initial_peers>\n"
           "            <peer><address>127.0.0.1</address></peer>\n"
           "            <peer><address>239.255.0.1</address></peer>\n"
           "            <peer><address>255.255.255.255</address></peer>\n";
    for (const std::string &peer : peers)
        out << "            <peer><address>" << peer << "</address></peer>\n";
    out << "          </initial_peers>\n"
           "        </discovery>\n"
           "      </domain_participant_qos>\n"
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

} // namespace

struct Bus::Impl
{
    explicit Impl(const databus::domain &where)
        : devices(databus::observer, "home_device", databus::intent::state, where)
        , rooms(databus::observer, "home_room", databus::intent::state, where)
        , states(databus::observer, "home_light_state", databus::intent::state, where)
        , targets(databus::observer, "home_light_target", databus::intent::state, where)
        , commands(databus::writer, "home_light_command", databus::intent::event, where)
    {
    }

    databus::topic<home::Device> devices;
    databus::topic<home::Room> rooms;
    databus::topic<home::LightState> states;
    databus::topic<home::LightTarget> targets;
    databus::topic<home::LightCommand> commands;
    std::atomic<int32_t> hubReaders{ 0 };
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
    if (!o.qosFile.empty()) {
        if (!writeQos(o.qosFile, o.peers) || !m->devices.load_config(o.qosFile.c_str(), kProfile).ok()) {
            *error = "can't write the hub's peer list to " + o.qosFile;
            m.reset();
            return false;
        }
    }

    // History from the persistence service and the hub: the newest of each light and room.
    const auto stored = [this](auto &topic) {
        topic.guarantees.persistent();
        topic.history_depth(2);   // the data, and a notification without data after it
        topic.watch.on_data_available = [this] {
            if (onActivity)
                onActivity();
        };
    };
    stored(m->devices);
    stored(m->rooms);
    stored(m->states);
    stored(m->targets);

    // The hub is the one reader of commands: while one is matched, the hub is there.
    Impl *impl = m.get();
    m->commands.watch.on_matched = [this, impl](const databus::match_status &s) {
        impl->hubReaders.store(s.current_count);
        if (onActivity)
            onActivity();
    };

    for (const auto &[name, s] : { std::pair{ "home_device", m->devices.join() }, std::pair{ "home_room", m->rooms.join() },
                                   std::pair{ "home_light_state", m->states.join() },
                                   std::pair{ "home_light_target", m->targets.join() },
                                   std::pair{ "home_light_command", m->commands.join() } }) {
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

} // namespace lumen::hub
