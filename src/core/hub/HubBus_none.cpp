#include "HubBus.h"

// Built without the Nexus SDK: no hub, and Lumen talks to the lights directly.
namespace lumen::hub {

struct Bus::Impl
{
};

bool Bus::available()
{
    return false;
}

Bus::Bus() = default;

Bus::~Bus() = default;

bool Bus::open(const Options &, std::string *error)
{
    *error = "this build of Lumen has no Nexus DDS";
    return false;
}

void Bus::close()
{
}

bool Bus::isOpen() const
{
    return false;
}

bool Bus::hubPresent() const
{
    return false;
}

Updates Bus::take()
{
    return {};
}

bool Bus::send(const Command &)
{
    return false;
}

bool Bus::sendSchedule(const std::string &, const ScheduleRecord &, bool)
{
    return false;
}

bool Bus::sendPlace(const std::string &, const PlaceRecord &)
{
    return false;
}

bool Bus::hubLightsLive() const
{
    return true;
}

bool Bus::hubKeepsScenes() const
{
    return false;
}

bool Bus::sendScene(const std::string &, SceneAction, const SceneRecord &, const std::vector<std::string> &)
{
    return false;
}

bool Bus::sendThermostat(const std::string &, const std::string &, ThermostatAction, float, float, float, ThermostatMode,
                         bool)
{
    return false;
}

bool Bus::sendTv(const std::string &, const std::string &, TvAction, bool, const std::string &)
{
    return false;
}

bool Bus::sendWeather(const std::string &, WeatherAction, const std::string &, const WeatherFoundRecord &, int32_t,
                      const std::string &)
{
    return false;
}

bool Bus::sendForgetComputer(const std::string &, const std::string &)
{
    return false;
}

bool Bus::sendTimer(const std::string &, TimerAction, const std::string &, const std::string &, int64_t)
{
    return false;
}

bool Bus::sendGroup(const std::string &, GroupAction, const LightGroupRecord &)
{
    return false;
}

bool Bus::sendHold(const std::string &, HoldAction, const std::string &, const std::string &)
{
    return false;
}

bool Bus::sendAvLink(const std::string &, AvLinkAction, const AvLinkRecord &)
{
    return false;
}

bool Bus::sendSetting(const std::string &, const std::string &, double, const std::string &)
{
    return false;
}

bool Bus::sendWatch(const std::string &, const std::string &, WatchAction, float, int32_t, bool, const std::string &)
{
    return false;
}

bool Bus::sendAv(const std::string &, const std::string &, AvAction, bool, int32_t, const std::string &)
{
    return false;
}

} // namespace lumen::hub
