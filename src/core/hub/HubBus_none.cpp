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

} // namespace lumen::hub
