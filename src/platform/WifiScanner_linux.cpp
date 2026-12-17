#include "WifiScanner.h"

#include <QProcess>
#include <QStandardPaths>

namespace lumen {

// Linux: through NetworkManager's nmcli, which every desktop Linux and Raspberry Pi OS has. A
// fresh scan needs NetworkManager's "wifi.scan" permission, which a desktop session has; without
// it, nmcli lists what the radio saw last.

namespace {

// Runs nmcli; nullopt with `error` set when it can't.
std::optional<QByteArray> nmcli(const QStringList &arguments, QString *error)
{
    QProcess process;
    process.start(QStringLiteral("nmcli"), arguments);
    if (!process.waitForStarted(3000)) {
        *error = QObject::tr("Couldn't run nmcli (NetworkManager).");
        return std::nullopt;
    }
    if (!process.waitForFinished(30000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        process.kill();
        const QString why = QString::fromUtf8(process.readAllStandardError()).trimmed();
        *error = QObject::tr("Wi-Fi scan failed: %1").arg(why.isEmpty() ? QObject::tr("nmcli didn't finish") : why);
        return std::nullopt;
    }
    return process.readAllStandardOutput();
}

// One line of `nmcli -t -e yes -f SSID,SIGNAL`: fields split at unescaped colons, "\:" and "\\"
// unescaped.
QStringList splitTerse(const QString &line)
{
    QStringList fields{ QString() };
    for (qsizetype i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (c == QLatin1Char('\\') && i + 1 < line.size())
            fields.last() += line.at(++i);
        else if (c == QLatin1Char(':'))
            fields << QString();
        else
            fields.last() += c;
    }
    return fields;
}

} // namespace

bool WifiScanner::platformSupported()
{
    return !QStandardPaths::findExecutable(QStringLiteral("nmcli")).isEmpty();
}

std::optional<QList<WifiScanner::Network>> WifiScanner::scanBlocking(QString *error)
{
    // "--rescan yes" waits for a fresh scan; refused one (no permission) falls back to the last.
    const QStringList fields{ QStringLiteral("-t"), QStringLiteral("-e"), QStringLiteral("yes"),
                              QStringLiteral("-f"), QStringLiteral("SSID,SIGNAL"),
                              QStringLiteral("device"), QStringLiteral("wifi"), QStringLiteral("list"),
                              QStringLiteral("--rescan") };
    std::optional<QByteArray> out = nmcli(fields + QStringList{ QStringLiteral("yes") }, error);
    if (!out)
        out = nmcli(fields + QStringList{ QStringLiteral("no") }, error);
    if (!out)
        return std::nullopt;
    error->clear();

    QList<WifiScanner::Network> networks;
    for (const QString &line : QString::fromUtf8(*out).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QStringList f = splitTerse(line);
        if (f.size() < 2 || f.at(0).isEmpty())
            continue;   // a hidden network
        // NetworkManager gives signal as 0-100 %; roughly dBm = % / 2 - 100, as NetworkManager maps it.
        networks.append({ f.at(0), f.at(1).toInt() / 2 - 100 });
    }
    if (networks.isEmpty()) {
        *error = QObject::tr("No Wi-Fi networks found. Is Wi-Fi turned on?");
        return std::nullopt;
    }
    return networks;
}

} // namespace lumen
