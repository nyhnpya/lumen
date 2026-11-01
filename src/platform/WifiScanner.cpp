#include "WifiScanner.h"

#include "Config.h"
#include "devices/DeviceManager.h"

#include <QCoreApplication>
#include <QPointer>
#include <QPermissions>
#include <QRegularExpression>
#include <QVariantMap>

#include <thread>

namespace lumen {

WifiScanner::WifiScanner(DeviceManager *devices, const Config *config, QObject *parent)
    : QObject(parent)
    , m_devices(devices)
    , m_config(config)
{
    connect(&m_timer, &QTimer::timeout, this, &WifiScanner::scan);
    if (m_config) {
        connect(m_config, &Config::changed, this, &WifiScanner::applyConfig);
        applyConfig();
    }
    // A light that drops off the network and starts its setup network shows as known.
    connect(m_devices, &DeviceManager::deviceAdded, this, [this] {
        if (!m_setupNetworks.isEmpty())
            emit changed();
    });
}

void WifiScanner::applyConfig()
{
    const int interval = m_config->value(Config::WifiScanIntervalMs);
    if (interval > 0 && supported())
        m_timer.start(interval);
    else
        m_timer.stop();
}

bool WifiScanner::supported() const
{
    return platformSupported();
}

bool WifiScanner::matchesSerial(const QString &macSuffix, const QString &serial)
{
    bool serialOk = false, suffixOk = false;
    const quint32 low = QString(serial).remove(QLatin1Char(':')).right(6).toUInt(&serialOk, 16);
    const quint32 suffix = macSuffix.toUInt(&suffixOk, 16);
    if (!serialOk || !suffixOk)
        return false;
    return suffix == low || suffix == ((low + 1) & 0xFFFFFF);
}

std::optional<WifiScanner::SetupNetwork> WifiScanner::parseSetupNetwork(const QString &ssid)
{
    // "LIFX Color A19 3A1F2B", "LIFX_Mini_W_3a1f2b", "LIFX Z 3A1F2B": LIFX, an optional product, and
    // the last three bytes of the MAC.
    static const QRegularExpression pattern(QStringLiteral("^(LIFX(?:[ _-].*?)?)[ _-]?([0-9A-Fa-f]{6})$"),
                                            QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = pattern.match(ssid.trimmed());
    if (!m.hasMatch())
        return std::nullopt;
    QString product = m.captured(1);
    product.replace(QLatin1Char('_'), QLatin1Char(' '));
    return SetupNetwork{ product.simplified(), m.captured(2).toLower() };
}

void WifiScanner::scan()
{
    if (m_scanning || !supported())
        return;

#if QT_CONFIG(permissions)
    // Wi-Fi network names count as location data on Apple platforms.
    QLocationPermission permission;
    switch (qApp->checkPermission(permission)) {
    case Qt::PermissionStatus::Undetermined:
        qApp->requestPermission(permission, this, [this](const QPermission &p) {
            if (p.status() == Qt::PermissionStatus::Granted)
                startScan();
            else
                finish({}, tr("Lumen needs Location permission to see Wi-Fi network names."));
        });
        return;
    case Qt::PermissionStatus::Denied:
        finish({}, tr("Allow Location for Lumen in System Settings › Privacy & Security › Location Services "
                      "to see Wi-Fi network names."));
        return;
    case Qt::PermissionStatus::Granted:
        break;
    }
#endif
    startScan();
}

void WifiScanner::startScan()
{
    m_scanning = true;
    m_error.clear();
    emit changed();

    // The platform scan blocks for a few seconds; keep it off the UI thread. The worker touches no
    // members, and the result is dropped if the scanner is gone by the time it finishes.
    QPointer<WifiScanner> self(this);
    std::thread([self] {
        QString error;
        const auto networks = scanBlocking(&error);
        QMetaObject::invokeMethod(qApp, [self, networks, error] {
            if (self)
                self->finish(networks.value_or(QList<Network>{}), networks ? QString() : error);
        }, Qt::QueuedConnection);
    }).detach();
}

void WifiScanner::finish(const QList<Network> &networks, const QString &error)
{
    m_scanning = false;
    m_error = error;
    if (error.isEmpty()) {
        m_lastScan = QDateTime::currentDateTime();
        m_setupNetworks = describe(networks);
    }
    emit changed();
}

QVariantList WifiScanner::describe(const QList<Network> &networks) const
{
    QVariantList out;
    for (const Network &n : networks) {
        const auto setup = parseSetupNetwork(n.ssid);
        if (!setup)
            continue;
        QVariantMap entry{ { QStringLiteral("ssid"), n.ssid },
                           { QStringLiteral("product"), setup->product },
                           { QStringLiteral("macSuffix"), setup->macSuffix },
                           { QStringLiteral("rssi"), n.rssi } };
        // Serials are "d0:73:d5:a0:fd:51"; the setup network names the last three bytes, of either the
        // serial or the Wi-Fi MAC, which on some models is the serial + 1.
        for (Device *d : m_devices->devices()) {
            if (matchesSerial(setup->macSuffix, d->serialString())) {
                entry.insert(QStringLiteral("knownSerial"), d->serialString());
                entry.insert(QStringLiteral("knownLabel"), d->label());
            }
        }
        out << entry;
    }
    return out;
}

} // namespace lumen
