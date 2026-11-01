#include "PacketLog.h"
#include "Config.h"
#include "Messages.h"

namespace lumen::lifx {

namespace {
constexpr qint64 kForgetAfterMs = 30'000;   // in-flight records older than this can't be replies any more
}

PacketLog::PacketLog(LanClient *client, const Config *config, QObject *parent)
    : QAbstractListModel(parent)
    , m_config(config)
    , m_source(client->source())
{
    m_clock.start();

    connect(client, &LanClient::packetSent, this, [this](const Header &h, const QHostAddress &to, quint16 port, int bytes) {
        Entry e{ QDateTime::currentDateTime(), Kind::Sent, QStringLiteral("%1:%2").arg(to.toString()).arg(port),
                 h.tagged ? QString() : serialToString(h.target), h.type, h.sequence, bytes };
        if (!h.tagged) {
            const quint64 k = key(h.target, h.sequence);
            auto it = m_inFlight.find(k);
            if (it != m_inFlight.end() && it->type == h.type) {
                e.kind = Kind::Retry;
                e.attempt = ++it->attempt;
                it->sentAt = m_clock.elapsed();
            } else {
                m_inFlight.insert(k, { m_clock.elapsed(), 0, h.type });
            }
        }
        append(std::move(e));
    });

    connect(client, &LanClient::packetReceived, this, [this](const Packet &p, const QHostAddress &from, quint16 port) {
        Entry e{ QDateTime::currentDateTime(), Kind::Received, QStringLiteral("%1:%2").arg(from.toString()).arg(port),
                 serialToString(p.header.target), p.header.type, p.header.sequence,
                 int(kHeaderSize + p.payload.size()) };
        if (p.header.source != m_source) {
            e.kind = Kind::Other;   // a reply meant for another app, seen because it was broadcast
        } else if (auto it = m_inFlight.find(key(p.header.target, p.header.sequence)); it != m_inFlight.end()) {
            e.rttMs = int(m_clock.elapsed() - it->sentAt);
            m_inFlight.erase(it);
        }
        append(std::move(e));
    });

    connect(client, &LanClient::requestFailed, this, [this](const Serial &target, quint16 type) {
        append({ QDateTime::currentDateTime(), Kind::Failed, QString(), serialToString(target), type });
    });
}

quint64 PacketLog::key(const Serial &s, quint8 sequence)
{
    quint64 k = 0;
    for (quint8 b : s)
        k = (k << 8) | b;
    return (k << 8) | sequence;
}

int PacketLog::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_visible.size();
}

QVariant PacketLog::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_visible.size())
        return {};
    const Entry &e = m_visible.at(index.row());
    switch (role) {
    case TimeRole: return e.time;
    case KindRole: return int(e.kind);
    case TextRole: return format(e, m_filter.isEmpty());
    case SerialRole: return e.serial;
    default: return {};
    }
}

QHash<int, QByteArray> PacketLog::roleNames() const
{
    return { { TimeRole, "time" }, { KindRole, "kind" }, { TextRole, "text" }, { SerialRole, "serial" } };
}

// One fixed-width line, as in the mockup: time, direction, peer, message, sequence, size, timing.
QString PacketLog::format(const Entry &e, bool withPeer)
{
    const QString time = e.time.toString(QStringLiteral("hh:mm:ss.zzz"));
    const QString name = messageName(e.type);
    const QString peer = withPeer ? (e.address.isEmpty() ? e.serial : e.address).leftJustified(21) + QLatin1Char(' ')
                                  : QString();
    const QString seq = QStringLiteral("seq %1").arg(e.sequence, 3);
    switch (e.kind) {
    case Kind::Sent:
        return QStringLiteral("%1  → %2%3 %4  %5 B").arg(time, peer, name.leftJustified(24), seq).arg(e.bytes);
    case Kind::Retry:
        return QStringLiteral("%1  ↻ %2%3 %4  retry %5").arg(time, peer, name.leftJustified(24), seq).arg(e.attempt);
    case Kind::Received:
    case Kind::Other: {
        QString line = QStringLiteral("%1  ← %2%3 %4  %5 B").arg(time, peer, name.leftJustified(24), seq).arg(e.bytes);
        if (e.rttMs >= 0)
            line += QStringLiteral("  %1 ms").arg(e.rttMs);
        if (e.kind == Kind::Other)
            line += QStringLiteral("  (another app)");
        return line;
    }
    case Kind::Failed:
        return QStringLiteral("%1  ✕ %2no reply to %3 after all retries").arg(time, peer, name);
    }
    return {};
}

bool PacketLog::visible(const Entry &e) const
{
    return m_filter.isEmpty() || e.serial == m_filter;
}

void PacketLog::append(Entry e)
{
    // Drop timing records for requests that will never be answered.
    const qint64 now = m_clock.elapsed();
    if (m_inFlight.size() > 512)
        m_inFlight.removeIf([now](const auto &it) { return now - it.value().sentAt > kForgetAfterMs; });

    m_all.append(e);
    const int limit = m_config ? m_config->value(Config::PacketLogLimit) : 2000;
    const int excess = m_all.size() - limit;
    if (excess > 0)
        m_all.remove(0, excess);

    if (m_paused || !visible(e))
        return;
    beginInsertRows({}, m_visible.size(), m_visible.size());
    m_visible.append(std::move(e));
    endInsertRows();
    if (m_visible.size() > limit) {
        const int drop = m_visible.size() - limit;
        beginRemoveRows({}, 0, drop - 1);
        m_visible.remove(0, drop);
        endRemoveRows();
    }
    emit countChanged();
}

void PacketLog::rebuild()
{
    beginResetModel();
    m_visible.clear();
    for (const Entry &e : std::as_const(m_all)) {
        if (visible(e))
            m_visible.append(e);
    }
    endResetModel();
    emit countChanged();
}

void PacketLog::setSerialFilter(const QString &serial)
{
    if (m_filter == serial)
        return;
    m_filter = serial;
    emit serialFilterChanged();
    if (!m_paused)
        rebuild();
}

void PacketLog::setPaused(bool paused)
{
    if (m_paused == paused)
        return;
    m_paused = paused;
    emit pausedChanged();
    if (!m_paused)
        rebuild();   // catch up on what arrived while paused
}

QString PacketLog::text() const
{
    QStringList lines;
    for (const Entry &e : m_visible)
        lines << format(e, m_filter.isEmpty());
    return lines.join(QLatin1Char('\n'));
}

void PacketLog::clear()
{
    m_all.clear();
    rebuild();
}

} // namespace lumen::lifx
