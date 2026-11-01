#include "AttGateway.h"
#include "Config.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>

namespace lumen {

namespace {

const QString kAddressKey = QStringLiteral("integrations/att/address");
const QString kPortsGroup = QStringLiteral("integrations/att/ports");

QString plain(QString html)
{
    html.replace(QRegularExpression(QStringLiteral("<[^>]*>")), QStringLiteral(" "));   // <br> separates words
    html.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    html.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    html.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    html.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    return html.simplified();
}

// Serial "d0:73:d5:31:6f:ae" → the MACs a light may use: the serial itself, and serial + 1.
QStringList macsFor(const QString &serial)
{
    bool ok = false;
    const quint64 value = QString(serial).remove(QLatin1Char(':')).toULongLong(&ok, 16);
    if (!ok)
        return {};
    QStringList macs;
    for (quint64 v : { value, value + 1 }) {
        const QString hex = QStringLiteral("%1").arg(v & 0xFFFFFFFFFFFFull, 12, 16, QLatin1Char('0'));
        QStringList parts;
        for (int i = 0; i < 12; i += 2)
            parts << hex.mid(i, 2);
        macs << parts.join(QLatin1Char(':'));
    }
    return macs;
}

// The gateway drops leading zeros in some octets ("d0:73:d5:65:0:d0"); compare canonical forms.
QString canonicalMac(const QString &mac)
{
    QStringList parts = mac.toLower().split(QLatin1Char(':'));
    for (QString &p : parts)
        p = p.rightJustified(2, QLatin1Char('0'));
    return parts.join(QLatin1Char(':'));
}

} // namespace

AttGateway::AttGateway(const Config *config, bool persistent, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_persistent(persistent)
    , m_network(new QNetworkAccessManager(this))
    , m_address(QStringLiteral("192.168.1.254"))
{
    if (persistent) {
        QSettings settings;
        m_address = settings.value(kAddressKey, m_address).toString();
        settings.beginGroup(kPortsGroup);
        for (const QString &port : settings.childKeys())
            m_portNames.insert(port, settings.value(port).toString());
    }
    connect(&m_timer, &QTimer::timeout, this, &AttGateway::refresh);
    if (m_config) {
        connect(m_config, &Config::changed, this, &AttGateway::applyConfig);
        applyConfig();
    }
}

void AttGateway::applyConfig()
{
    const int interval = m_config->value(Config::GatewayRefreshMs);
    if (interval > 0 && !m_address.isEmpty()) {
        if (!m_timer.isActive() || m_timer.interval() != interval) {
            m_timer.start(interval);
            if (m_lastRead.isNull() && !m_reading)
                QTimer::singleShot(0, this, &AttGateway::refresh);
        }
    } else {
        m_timer.stop();
    }
}

void AttGateway::setAddress(const QString &address)
{
    const QString trimmed = address.trimmed();
    if (trimmed == m_address)
        return;
    m_address = trimmed;
    if (m_persistent)
        QSettings().setValue(kAddressKey, m_address);
    m_clients.clear();
    m_lastRead = {};
    m_error.clear();
    emit settingsChanged();
    ++m_revision;
    emit changed();
    m_timer.stop();
    if (m_config)
        applyConfig();
}

void AttGateway::setPortName(const QString &port, const QString &name)
{
    const QString trimmed = name.trimmed();
    if (m_portNames.value(port) == trimmed)
        return;
    if (trimmed.isEmpty())
        m_portNames.remove(port);
    else
        m_portNames.insert(port, trimmed);
    if (m_persistent) {
        QSettings settings;
        settings.beginGroup(kPortsGroup);
        if (trimmed.isEmpty())
            settings.remove(port);
        else
            settings.setValue(port, trimmed);
    }
    ++m_revision;
    emit changed();
}

void AttGateway::refresh()
{
    if (m_reading || m_address.isEmpty())
        return;
    m_reading = true;
    emit changed();

    QNetworkRequest request(QUrl(QStringLiteral("http://%1/cgi-bin/devices.ha").arg(m_address)));
    request.setTransferTimeout(m_config ? m_config->value(Config::GatewayTimeoutMs) : 30'000);
    QNetworkReply *reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        m_reading = false;
        if (reply->error() != QNetworkReply::NoError) {
            m_error = tr("Couldn't read the gateway's device list at %1: %2").arg(m_address, reply->errorString());
        } else {
            const QList<Client> clients = parseDeviceList(QString::fromLatin1(reply->readAll()));
            if (clients.isEmpty()) {
                m_error = tr("%1 answered, but not with an AT&T device list.").arg(m_address);
            } else {
                m_error.clear();
                m_clients = clients;
                m_lastRead = QDateTime::currentDateTime();
            }
        }
        ++m_revision;
        emit changed();
    });
}

void AttGateway::load(const QString &html)
{
    m_clients = parseDeviceList(html);
    m_lastRead = QDateTime::currentDateTime();
    ++m_revision;
    emit changed();
}

QStringList AttGateway::ports() const
{
    QStringList out;
    for (const Client &c : m_clients) {
        if (c.connection.kind == Connection::Kind::Ethernet && c.mac.startsWith(QLatin1String("d0:73:d5"))
            && !out.contains(c.connection.port))
            out << c.connection.port;
    }
    out.sort();
    return out;
}

AttGateway::Connection AttGateway::parseConnection(const QString &text)
{
    Connection c;
    c.raw = text;
    // "Wi-Fi 2.4 GHz Type: Home Name: ATTIbAuWQs", "Wi-Fi 5 GHz Radio-2 Type: Home Name: …"
    static const QRegularExpression wifi(
        QStringLiteral("^Wi-Fi\\s+([\\d.]+\\s*GHz)(?:\\s+Radio-\\d+)?(?:\\s+Type:\\s*\\S+)?(?:\\s+Name:\\s*(.+))?$"));
    static const QRegularExpression ethernet(QStringLiteral("^Ethernet\\s+(\\S+)"));
    if (const auto m = wifi.match(text); m.hasMatch()) {
        c.kind = Connection::Kind::WiFi;
        c.band = m.captured(1);
        c.network = m.captured(2).trimmed();
    } else if (const auto m = ethernet.match(text); m.hasMatch()) {
        c.kind = Connection::Kind::Ethernet;
        c.port = m.captured(1);
    }
    return c;
}

// The page is a series of two-column tables, one per device: <th>Field</th><td>Value</td> rows,
// each device starting with "MAC Address". IPv6 rows repeat some field names; the first wins.
QList<AttGateway::Client> AttGateway::parseDeviceList(const QString &html)
{
    static const QRegularExpression row(QStringLiteral("<tr[^>]*>\\s*<th[^>]*>(.*?)</th>\\s*<td[^>]*>(.*?)</td>"),
                                        QRegularExpression::CaseInsensitiveOption
                                            | QRegularExpression::DotMatchesEverythingOption);
    QList<Client> clients;
    QSet<QString> seen;
    for (auto it = row.globalMatch(html); it.hasNext();) {
        const auto m = it.next();
        const QString key = plain(m.captured(1)), value = plain(m.captured(2));
        if (key == QLatin1String("MAC Address")) {
            clients.append({ canonicalMac(value) });
            seen.clear();
            continue;
        }
        if (clients.isEmpty() || seen.contains(key))
            continue;
        seen.insert(key);
        Client &c = clients.last();
        if (key == QLatin1String("IPv4 Address / Name")) {
            const QStringList parts = value.split(QLatin1Char('/'));
            c.ip = parts.value(0).trimmed();
            c.name = parts.mid(1).join(QLatin1Char('/')).trimmed();
        } else if (key == QLatin1String("Status")) {
            c.active = value.compare(QLatin1String("on"), Qt::CaseInsensitive) == 0;
        } else if (key == QLatin1String("Connection Type")) {
            c.connection = parseConnection(value);
        }
    }
    return clients;
}

const AttGateway::Client *AttGateway::find(const QString &ip, const QString &serial) const
{
    for (const Client &c : m_clients) {
        if (!ip.isEmpty() && c.ip == ip)
            return &c;
    }
    const QStringList macs = macsFor(serial);
    for (const Client &c : m_clients) {
        if (macs.contains(c.mac))
            return &c;
    }
    return nullptr;
}

QString AttGateway::describe(const QString &ip, const QString &serial) const
{
    const Client *c = find(ip, serial);
    if (!c)
        return {};
    const Connection &k = c->connection;
    switch (k.kind) {
    case Connection::Kind::WiFi:
        return tr("%1 · %2").arg(k.network.isEmpty() ? tr("Gateway Wi-Fi") : k.network, k.band);
    case Connection::Kind::Ethernet: {
        const QString name = m_portNames.value(k.port);
        return name.isEmpty() ? tr("Port %1").arg(k.port) : tr("%1 · %2").arg(name, k.port);
    }
    case Connection::Kind::Unknown:
        break;
    }
    return k.raw;
}

} // namespace lumen
