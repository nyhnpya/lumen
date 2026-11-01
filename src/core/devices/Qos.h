#pragma once

namespace lumen {

// Delivery guarantee for a control request, after DDS's reliability QoS.
//
// "Delivered" means the device reports the requested value, not that a packet arrived: an ack only
// proves the bulb heard us. Requests are keep-last per attribute, so a newer request for the same
// attribute (power, colour, label) replaces an older one that is still being delivered.
struct Qos
{
    enum class Reliability {
        BestEffort,   // one packet, no ack, nothing pending; the next poll shows whether it took
        Reliable,     // repeat until the device reports the value, or the deadline passes
    };

    Reliability reliability = Reliability::Reliable;
    int deadlineMs = 10'000;   // Reliable only: give up and report failure after this long

    static Qos bestEffort() { return { Reliability::BestEffort, 0 }; }
    static Qos reliable(int deadlineMs = 10'000) { return { Reliability::Reliable, deadlineMs }; }
};

} // namespace lumen
