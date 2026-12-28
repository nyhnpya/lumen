#include "Config.h"

#include <QSettings>
#include <QVariantMap>

#include <algorithm>

namespace lumen {

namespace {

// Order matches Config::Key.
constexpr std::array<Config::Field, Config::KeyCount> kFields{ {
    { "pollIntervalMs", "Polling", "Light state", "ms", 500, 60'000, 500, 5'000,
      "How often each light is asked for its power, colour and name. LIFX lights never report on their own, "
      "so this is how quickly changes from other apps and switches show up." },
    { "wifiPollIntervalMs", "Polling", "Wi-Fi signal", "ms", 5'000, 600'000, 5'000, 60'000,
      "How often each light is asked for its signal strength." },
    { "offlineAfterMisses", "Polling", "Not responding after", "missed polls", 1, 10, 1, 2,
      "Consecutive unanswered polls before a light is shown as not responding." },
    { "discoveryIntervalMs", "Polling", "Look for new lights", "ms", 5'000, 600'000, 5'000, 30'000,
      "How often Lumen broadcasts to find lights it hasn't seen yet." },

    { "sweepHostsPerSecond", "Finding lights", "Sweep speed", "hosts/s", 10, 1'000, 10, 100,
      "How fast a subnet sweep sends GetService to each address. A sweep finds lights that broadcasts "
      "don't reach, such as on another subnet." },
    { "sweepMaxHosts", "Finding lights", "Largest sweep", "hosts", 16, 65'536, 16, 1'024,
      "The most addresses one sweep will try. Your own subnet is narrowed to the /24 around this "
      "computer when it is bigger than this." },
    { "wifiScanIntervalMs", "Finding lights", "Scan Wi-Fi for new lights every", "ms", 0, 3'600'000, 30'000, 0,
      "New and reset lights broadcast their own setup Wi-Fi network. 0 scans only when you ask; a scan can "
      "briefly slow this computer's Wi-Fi." },
    { "gatewayRefreshMs", "Finding lights", "Read the AT&T gateway every", "ms", 0, 3'600'000, 5'000, 60'000,
      "How often Lumen reads the gateway's device list to show which network each light is on. 0 turns it off." },
    { "gatewayTimeoutMs", "Finding lights", "Gateway read timeout", "ms", 2'000, 120'000, 1'000, 30'000,
      "How long to wait for the gateway's device list. AT&T gateways can take over 10 seconds to produce it." },

    { "cloudRefreshMs", "LIFX Cloud", "Read LIFX Cloud every", "ms", 0, 3'600'000, 30'000, 300'000,
      "How often Lumen re-reads your LIFX Cloud lights and scenes. 0 reads only when you press Sync. "
      "LIFX allows 120 requests a minute; each read uses two." },
    { "cloudTimeoutMs", "LIFX Cloud", "LIFX Cloud timeout", "ms", 2'000, 120'000, 1'000, 15'000,
      "How long to wait for LIFX Cloud to answer." },

    { "setupFindTimeoutMs", "Setting lights up", "Find the light on its setup network", "ms", 5'000, 120'000, 1'000, 20'000,
      "After joining a light's setup network, how long to look for the light before giving up and going back." },
    { "setupLeaveTimeoutMs", "Setting lights up", "Wait for the light to switch networks", "ms", 5'000, 180'000, 1'000, 30'000,
      "After sending a light your Wi-Fi details, how long to stay on its setup network watching for it to leave. "
      "If it's still answering after this, it didn't act on them." },
    { "setupReturnTimeoutMs", "Setting lights up", "Rejoin your Wi-Fi", "ms", 5'000, 180'000, 1'000, 45'000,
      "How long to wait for this computer to get back on your Wi-Fi after leaving a light's setup network." },
    { "setupJoinTimeoutMs", "Setting lights up", "Wait for the light on your Wi-Fi", "ms", 15'000, 600'000, 5'000, 120'000,
      "After sending a light your Wi-Fi details, how long to wait for it to show up on your network." },

    { "reliableDeadlineMs", "Delivery", "Reliable deadline", "ms", 1'000, 60'000, 500, 10'000,
      "How long a change keeps being re-sent until the light reports it. After this the light shows a failure." },
    { "replyTimeoutMs", "Delivery", "Reply timeout", "ms", 50, 5'000, 50, 250,
      "Wait for a reply before retrying. Each retry waits twice as long as the one before." },
    { "readRetries", "Delivery", "Retries for reads", "retries", 0, 10, 1, 3,
      "Retries for a status request before that poll counts as missed." },
    { "setAckRetries", "Delivery", "Retries per change attempt", "retries", 0, 10, 1, 2,
      "Retries waiting for a light to acknowledge a change, before Reliable delivery starts a fresh attempt." },
    { "minMessageGapMs", "Delivery", "Gap between messages", "ms", 10, 1'000, 5, 50,
      "Minimum time between messages to the same light. LIFX lights drop traffic above about 20 per second (50 ms)." },

    { "fadeMs", "Transitions", "Fade", "ms", 0, 10'000, 50, 250,
      "Transition time for power and colour changes." },
    { "previewFadeMs", "Transitions", "Fade while dragging", "ms", 0, 2'000, 10, 100,
      "Transition time for the values sent while a slider or the colour wheel is being dragged." },
    { "previewThrottleMs", "Transitions", "Send while dragging every", "ms", 30, 1'000, 10, 120,
      "How often values are sent while dragging. These are best effort; the value on release is Reliable." },

    { "colorTolerancePermille", "Confirmation", "Colour match", "‰", 0, 100, 1, 10,
      "How close (per mille of full scale) the reported hue, saturation and brightness must be to count as confirmed. "
      "Lights round what they are sent." },
    { "kelvinTolerance", "Confirmation", "White temperature match", "K", 0, 500, 10, 50,
      "How close the reported white temperature must be to count as confirmed." },

    { "packetLogLimit", "Workbench", "Packet log length", "messages", 100, 20'000, 100, 2'000,
      "How many messages the Workbench packet log keeps. Older ones are dropped." },
    { "identifyCycles", "Workbench", "Identify pulses", "pulses", 1, 20, 1, 3,
      "How many times a light pulses when you press Identify." },
    { "identifyPeriodMs", "Workbench", "Identify pulse length", "ms", 100, 5'000, 50, 600,
      "Length of each Identify pulse." },

    { "auditWeakSignalDbm", "Audit", "Weak Wi-Fi below", "dBm", -100, -30, 1, -70,
      "Lights with a weaker signal than this are flagged as a warning. -50 is excellent, -70 is fair." },
    { "auditVeryWeakSignalDbm", "Audit", "Very weak Wi-Fi below", "dBm", -100, -30, 1, -80,
      "Lights with a weaker signal than this are flagged as critical: expect slow and dropped commands." },
    { "auditMissedPollsPercent", "Audit", "Unreliable above", "%", 1, 100, 1, 5,
      "Lights that leave more than this share of Lumen's regular polls unanswered, even after retries, are "
      "flagged as unreliable." },
    { "auditMinPolls", "Audit", "Judge reliability after", "polls", 5, 1'000, 5, 20,
      "How many polls a light needs before its missed share counts, so one early miss isn't a finding." },
    { "auditRestartedMinutes", "Audit", "Restarted recently within", "min", 0, 10'080, 5, 60,
      "Lights that started up less than this long ago are flagged: a restart means it lost power (a switch, a "
      "power blip) or crashed. 0 turns the check off." },
    { "returnHomeAfterS", "Screen", "Back to Home after", "s", 0, 3'600, 5, 30,
      "With no touch, click, key or scroll for this long, Lumen closes the light drawer and shows Home. An "
      "editor or other window that's open gets four times as long first, so work in it isn't lost to a "
      "pause. 0 stays where you left it." },
    { "screenSaverAfterS", "Screen", "Screen saver after", "s", 0, 3'600, 5, 60,
      "With Home showing and no touch, click, key or scroll for this long, Lumen shows its screen saver: "
      "the logo, the time and date, and the weather. A touch brings Home back. 0 never shows it." },
    { "thermostatConfirmS", "Climate", "Wait for a thermostat to confirm", "s", 5, 600, 5, 90,
      "A temperature you ask for shows, marked as asked, until the thermostat reports it. If it hasn't after this "
      "long, Lumen shows what the thermostat reports again and says it didn't take." },
    { "hubDiscoveryHeartbeatMs", "Hub", "Repeat what this app offers and wants every", "ms", 100, 10'000, 100, 3'000,
      "How soon a lost discovery message (which topics this app writes and reads) is sent again. The hub's "
      "data and commands flow only once both sides have heard these, so a shorter time finds the hub sooner "
      "after a loss, but on 2026-12-25 0.5 s found the hub no sooner and sometimes not at all. Takes effect the next time Lumen joins the hub." },
    { "hubLeaseS", "Hub", "Forget this app when it goes quiet for", "s", 5, 600, 5, 100,
      "How long the hub keeps sending to this app after it stops being heard (closed, asleep, off the "
      "network). The hub stops wasting Wi-Fi on it after this long. Lumen announces itself three times in "
      "each lease. Takes effect the next time Lumen joins the hub." },
    { "hubSlowS", "Hub", "Say the hub hasn't answered after", "s", 3, 300, 1, 15,
      "While Lumen starts, Home says \"Loading your home…\". If Lumen Hub still hasn't sent the home after this "
      "long, it says the hub hasn't answered yet, and where Lumen is looking for it." },
} };

} // namespace

Config::Config(bool persistent, QObject *parent)
    : QObject(parent)
    , m_persistent(persistent)
{
    for (int i = 0; i < KeyCount; ++i)
        m_values[i] = kFields[i].defaultValue;
    if (!persistent)
        return;
    QSettings settings;
    for (int i = 0; i < KeyCount; ++i) {
        const Field &f = kFields[i];
        m_values[i] = std::clamp(settings.value(QStringLiteral("config/") + QLatin1String(f.key), f.defaultValue).toInt(),
                                 f.min, f.max);
    }
}

const Config::Field &Config::field(Key key)
{
    return kFields[key];
}

void Config::setValue(Key key, int value)
{
    const Field &f = kFields[key];
    value = std::clamp(value, f.min, f.max);
    if (m_values[key] == value)
        return;
    m_values[key] = value;
    store(key);
    ++m_revision;
    emit changed();
}

int Config::indexOf(const QString &key) const
{
    for (int i = 0; i < KeyCount; ++i) {
        if (key == QLatin1String(kFields[i].key))
            return i;
    }
    return -1;
}

int Config::value(const QString &key) const
{
    const int i = indexOf(key);
    return i < 0 ? 0 : m_values[i];
}

void Config::setValue(const QString &key, int value)
{
    if (const int i = indexOf(key); i >= 0)
        setValue(static_cast<Key>(i), value);
}

void Config::reset(const QString &key)
{
    if (const int i = indexOf(key); i >= 0)
        setValue(static_cast<Key>(i), kFields[i].defaultValue);
}

void Config::resetAll()
{
    for (int i = 0; i < KeyCount; ++i)
        setValue(static_cast<Key>(i), kFields[i].defaultValue);
}

void Config::store(Key key)
{
    if (!m_persistent)
        return;
    const Field &f = kFields[key];
    QSettings settings;
    const QString name = QStringLiteral("config/") + QLatin1String(f.key);
    // Only overrides are saved, so new defaults in later versions still reach people who never changed them.
    if (m_values[key] == f.defaultValue)
        settings.remove(name);
    else
        settings.setValue(name, m_values[key]);
}

QVariantList Config::fields() const
{
    QVariantList out;
    for (const Field &f : kFields) {
        out << QVariantMap{ { QStringLiteral("key"), QString::fromLatin1(f.key) },
                            { QStringLiteral("group"), QString::fromUtf8(f.group) },
                            { QStringLiteral("label"), QString::fromUtf8(f.label) },
                            { QStringLiteral("unit"), QString::fromUtf8(f.unit) },
                            { QStringLiteral("min"), f.min },
                            { QStringLiteral("max"), f.max },
                            { QStringLiteral("step"), f.step },
                            { QStringLiteral("defaultValue"), f.defaultValue },
                            { QStringLiteral("help"), QString::fromUtf8(f.help) } };
    }
    return out;
}

} // namespace lumen
