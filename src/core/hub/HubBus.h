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

// What arrived since the last take(): the newest of each, and what was disposed.
struct Updates
{
    std::vector<DeviceRecord> devices;
    std::vector<std::string> goneDevices;
    std::vector<RoomRecord> rooms;
    std::vector<std::string> goneRooms;
    std::vector<StateRecord> states;
    std::vector<TargetRecord> targets;

    bool empty() const
    {
        return devices.empty() && goneDevices.empty() && rooms.empty() && goneRooms.empty() && states.empty()
               && targets.empty();
    }
};

class Bus
{
public:
    struct Options
    {
        int32_t domain = 157;
        std::string participant = "lumen";
        // More addresses to announce to: each local network's broadcast address, and a hub on
        // another subnet or over a VPN.
        std::vector<std::string> peers;
        // Where to write the participant QoS with the announce list: this host, the multicast group
        // and `peers` (Nexus reads QoS from a file). Empty: multicast only.
        std::string qosFile;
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

    Updates take();
    bool send(const Command &command);

private:
    struct Impl;
    std::unique_ptr<Impl> m;
};

} // namespace lumen::hub
