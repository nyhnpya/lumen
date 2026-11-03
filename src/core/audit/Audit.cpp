#include "Audit.h"

#include "Config.h"
#include "devices/Device.h"
#include "devices/DeviceManager.h"

#include <QDateTime>
#include <QLocale>
#include <QRegularExpression>

namespace lumen {

namespace {

// Each kind of finding, in the order they're listed within a severity, with what to do about it.
struct Kind
{
    const char *kind;
    const char *one;     // title for one light
    const char *many;    // for several; %1 is the count
    const char *advice;
};

constexpr Kind kKinds[] = {
    { "offline", "Not responding", "%1 lights not responding",
      "Check the wall switch or breaker first: a light without power can't answer. If it's lit, it may have "
      "dropped off Wi-Fi or gone back to setup mode: Scan Wi-Fi in the Workbench." },
    { "veryWeakSignal", "Very weak Wi-Fi", "%1 lights with very weak Wi-Fi",
      "Expect slow and dropped commands. Put an access point closer, or reset the light and set it up on a "
      "nearer network (Workbench › Scan Wi-Fi › Connect)." },
    { "unreliable", "Leaves polls unanswered", "%1 lights leave polls unanswered",
      "Lumen asks every light for its state regularly; these often don't answer, even after retries. Usually "
      "weak Wi-Fi or a busy access point." },
    { "cloudOffline", "Offline in LIFX Cloud", "%1 lights offline in LIFX Cloud",
      "They work on your network but can't reach the LIFX servers, so Alexa and the LIFX app away from home "
      "can't control them. Turning the light off and on at the switch usually reconnects it." },
    { "cloudMissing", "Not in your LIFX account", "%1 lights not in your LIFX account",
      "Alexa and the LIFX app only see lights in your account. Add them with the LIFX app." },
    { "weakSignal", "Weak Wi-Fi", "%1 lights with weak Wi-Fi",
      "Commands may sometimes be slow or need retries. A closer access point helps." },
    { "restarted", "Restarted recently", "%1 lights restarted recently",
      "A light restarts when it loses power (a switch, a power blip) or crashes. One restart is normal; repeated "
      "ones point at wiring, a dimmer, or a firmware problem." },
    { "firmware", "Older firmware", "%1 lights with older firmware",
      "Another light of the same model runs newer firmware. Update it in the LIFX app (the light's settings). "
      "Lumen doesn't update firmware." },
    { "notSeen", "Not seen since Lumen started", "%1 lights not seen since Lumen started",
      "Lumen remembers every light it has found. These haven't answered yet, usually because they're switched "
      "off at the wall; they'll come back when the power does. Forget any you've removed or replaced." },
    { "noRoom", "Not in a room", "%1 lights not in a room",
      "Open the light and use “Open in Workbench” to put it in a room." },
    { "defaultName", "Still has its default name", "%1 lights with default names",
      "Give each light a name you'll recognise: open it on Home and tap its name." },
    { "noSetupCode", "No setup code saved", "%1 lights without a saved setup code",
      "You'll need the HomeKit/Matter code to add the light to Apple Home or another Matter app. It's on the "
      "light or its box; save it in the Workbench." },
};

const Kind *kindOf(const QString &kind)
{
    for (const Kind &k : kKinds) {
        if (kind == QLatin1String(k.kind))
            return &k;
    }
    return nullptr;
}

int orderOf(const QString &kind)
{
    for (int i = 0; i < int(std::size(kKinds)); ++i) {
        if (kind == QLatin1String(kKinds[i].kind))
            return i;
    }
    return int(std::size(kKinds));
}

QString severityName(Audit::Severity s)
{
    switch (s) {
    case Audit::Severity::Critical: return QStringLiteral("critical");
    case Audit::Severity::Warning: return QStringLiteral("warning");
    case Audit::Severity::Info: break;
    }
    return QStringLiteral("info");
}

qint64 liveUptimeMs(const Device *d)
{
    if (!d->uptimeSampledAt().isValid())
        return -1;
    return d->uptimeMs() + d->uptimeSampledAt().msecsTo(QDateTime::currentDateTime());
}

QString describeDuration(qint64 ms)
{
    const qint64 min = ms / 60'000;
    if (min < 60)
        return Audit::tr("up %1 min").arg(min);
    return Audit::tr("up %1 h %2 min").arg(min / 60).arg(min % 60);
}

} // namespace

Audit::Audit(DeviceManager *manager, QObject *parent)
    : QObject(parent)
    , m_manager(manager)
{
    m_pending.setSingleShot(true);
    m_pending.setInterval(300);
    connect(&m_pending, &QTimer::timeout, this, &Audit::update);
    m_tick.setInterval(60'000);
    connect(&m_tick, &QTimer::timeout, this, &Audit::scheduleUpdate);
    m_tick.start();

    auto watch = [this](Device *d) { connect(d, &Device::changed, this, &Audit::scheduleUpdate); };
    for (Device *d : m_manager->devices())
        watch(d);
    connect(m_manager, &DeviceManager::deviceAdded, this, [this, watch](Device *d) {
        watch(d);
        scheduleUpdate();
    });
    connect(m_manager, &DeviceManager::deviceRemoved, this, &Audit::scheduleUpdate);
    connect(m_manager->config(), &Config::changed, this, &Audit::scheduleUpdate);
    scheduleUpdate();
}

void Audit::scheduleUpdate()
{
    if (!m_pending.isActive())
        m_pending.start();
}

bool Audit::isDefaultName(const QString &label)
{
    // The factory label: "LIFX" and the product, often with the last six digits of the MAC address,
    // e.g. "LIFX Bulb", "LIFX Z 40DA6B".
    static const QRegularExpression factory(QStringLiteral("^LIFX(\\s+[\\w+-]+)*$"),
                                            QRegularExpression::CaseInsensitiveOption);
    return label.trimmed().isEmpty() || factory.match(label.trimmed()).hasMatch();
}

QString Audit::title(const QString &kind, int count)
{
    const Kind *k = kindOf(kind);
    if (!k)
        return kind;
    return count == 1 ? tr(k->one) : tr(k->many).arg(count);
}

QList<Audit::Finding> Audit::check(const Device *d) const
{
    const Config *config = m_manager->config();
    QList<Finding> out;
    const QString serial = d->serialString();

    // Remembered from an earlier run: most likely just without power, so a tidy-up, not a fault.
    if (d->remembered()) {
        out << Finding{ QStringLiteral("notSeen"), Severity::Info,
                        d->lastSeen().isValid() ? tr("last seen %1").arg(QLocale().toString(d->lastSeen().date(), QStringLiteral("MMM d")))
                                                : QString() };
        return out;
    }

    if (!d->online()) {
        out << Finding{ QStringLiteral("offline"), Severity::Critical,
                        d->lastSeen().isValid() ? tr("last seen %1").arg(d->lastSeen().toString(QStringLiteral("ddd h:mm ap")))
                                                : QString() };
    } else {
        // Signal: 0 means not read yet.
        if (const int rssi = d->rssi(); rssi != 0) {
            if (rssi < config->value(Config::AuditVeryWeakSignalDbm))
                out << Finding{ QStringLiteral("veryWeakSignal"), Severity::Critical, tr("%1 dBm").arg(rssi) };
            else if (rssi < config->value(Config::AuditWeakSignalDbm))
                out << Finding{ QStringLiteral("weakSignal"), Severity::Warning, tr("%1 dBm").arg(rssi) };
        }

        const int polls = d->pollsAnswered() + d->pollsMissed();
        if (polls >= config->value(Config::AuditMinPolls)
            && d->pollsMissed() * 100 > config->value(Config::AuditMissedPollsPercent) * polls)
            out << Finding{ QStringLiteral("unreliable"), Severity::Warning,
                            tr("%1 of %2 unanswered").arg(d->pollsMissed()).arg(polls) };

        const qint64 up = liveUptimeMs(d);
        const int restartedMin = config->value(Config::AuditRestartedMinutes);
        if (restartedMin > 0 && up >= 0 && up < qint64(restartedMin) * 60'000)
            out << Finding{ QStringLiteral("restarted"), Severity::Warning, describeDuration(up) };

        if (m_cloudStatus) {
            const QString cloud = m_cloudStatus(serial);
            if (cloud == QLatin1String("missing"))
                out << Finding{ QStringLiteral("cloudMissing"), Severity::Warning, {} };
            else if (cloud == QLatin1String("offline"))
                out << Finding{ QStringLiteral("cloudOffline"), Severity::Warning, {} };
        }

        // Setup gaps, once the light has told us its name and room.
        if (!d->label().isEmpty() && isDefaultName(d->label()))
            out << Finding{ QStringLiteral("defaultName"), Severity::Info, {} };
        if (d->roomKey() == Device::kNoRoom)
            out << Finding{ QStringLiteral("noRoom"), Severity::Info, {} };
    }

    if (d->firmwareBehind())
        out << Finding{ QStringLiteral("firmware"), Severity::Warning,
                        tr("%1, newest seen %2").arg(d->firmware(), d->newestFirmware()) };
    if (m_hasSetupCode && !m_hasSetupCode(serial))
        out << Finding{ QStringLiteral("noSetupCode"), Severity::Info, {} };
    return out;
}

void Audit::update()
{
    struct Group
    {
        Severity severity = Severity::Info;
        QVariantList lights;
    };
    QHash<QString, Group> groups;
    struct Row
    {
        Severity worst;
        bool any;
        QString label;
        QVariantMap map;
    };
    QList<Row> rows;
    m_healthy = m_warnings = m_critical = m_remembered = 0;

    for (Device *d : m_manager->devices()) {
        const QList<Finding> findings = check(d);
        const QString label = d->label().isEmpty() ? d->serialString() : d->label();
        const QString room = d->roomKey() == Device::kNoRoom ? QString() : d->group();

        bool problem = false;
        Severity worst = Severity::Info;
        QStringList titles;
        for (const Finding &f : findings) {
            Group &g = groups[f.kind];
            g.severity = std::max(g.severity, f.severity);
            g.lights << QVariantMap{ { QStringLiteral("device"), QVariant::fromValue<QObject *>(d) },
                                     { QStringLiteral("serial"), d->serialString() },
                                     { QStringLiteral("label"), label },
                                     { QStringLiteral("room"), room },
                                     { QStringLiteral("detail"), f.detail } };
            titles << title(f.kind, 1);
            if (f.severity != Severity::Info) {
                problem = true;
                worst = std::max(worst, f.severity);
            }
        }
        if (d->remembered())
            ++m_remembered;
        else if (!problem)
            ++m_healthy;
        else if (worst == Severity::Critical)
            ++m_critical;
        else
            ++m_warnings;

        const int polls = d->pollsAnswered() + d->pollsMissed();
        rows << Row{ worst, problem, label,
                     { { QStringLiteral("device"), QVariant::fromValue<QObject *>(d) },
                       { QStringLiteral("serial"), d->serialString() },
                       { QStringLiteral("label"), label },
                       { QStringLiteral("room"), room },
                       { QStringLiteral("severity"), problem ? severityName(worst) : QString() },
                       { QStringLiteral("uptimeMs"), liveUptimeMs(d) },
                       { QStringLiteral("missedPercent"), polls ? 100.0 * d->pollsMissed() / polls : -1.0 },
                       { QStringLiteral("cloud"), m_cloudStatus ? m_cloudStatus(d->serialString()) : QString() },
                       { QStringLiteral("findings"), titles } } };
    }

    // Issues: worst first, then in the order of kKinds.
    QStringList kinds = groups.keys();
    std::sort(kinds.begin(), kinds.end(), [&](const QString &a, const QString &b) {
        if (groups[a].severity != groups[b].severity)
            return groups[a].severity > groups[b].severity;
        return orderOf(a) < orderOf(b);
    });
    m_issues.clear();
    for (const QString &kind : std::as_const(kinds)) {
        Group &g = groups[kind];
        std::sort(g.lights.begin(), g.lights.end(), [](const QVariant &a, const QVariant &b) {
            return compareNames(a.toMap().value(QStringLiteral("label")).toString(),
                                b.toMap().value(QStringLiteral("label")).toString()) < 0;
        });
        const Kind *k = kindOf(kind);
        m_issues << QVariantMap{ { QStringLiteral("kind"), kind },
                                 { QStringLiteral("severity"), severityName(g.severity) },
                                 { QStringLiteral("title"), title(kind, int(g.lights.size())) },
                                 { QStringLiteral("advice"), k ? tr(k->advice) : QString() },
                                 { QStringLiteral("lights"), g.lights } };
    }

    // Lights: problems first (worst first), then by name.
    std::stable_sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
        if (a.any != b.any)
            return a.any;
        if (a.worst != b.worst)
            return a.worst > b.worst;
        return compareNames(a.label, b.label) < 0;
    });
    m_lights.clear();
    for (const Row &r : std::as_const(rows))
        m_lights << r.map;

    m_cloudChecked = false;
    if (m_cloudStatus) {
        for (Device *d : m_manager->devices()) {
            if (!m_cloudStatus(d->serialString()).isEmpty()) {
                m_cloudChecked = true;
                break;
            }
        }
    }
    emit changed();
}

} // namespace lumen
