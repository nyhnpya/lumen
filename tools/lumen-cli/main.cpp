// Terminal companion to Lumen: discover devices and poke them, using the same core as the app.
//
//   lumen-cli discover [--wait 3]
//   lumen-cli power "Floor Lamp" off
//   lumen-cli discover --no-broadcast --scan 127.0.0.1:56701-56720

#include "devices/DeviceManager.h"
#include "hub/HubLink.h"
#include "lifx/Discovery.h"
#include "lifx/LanClient.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QTextStream>
#include <QTimer>

#include <algorithm>

using namespace lumen;

namespace {

QTextStream out(stdout);
QTextStream err(stderr);

void printTable(const QList<Device *> &devices)
{
    QList<Device *> sorted = devices;
    std::sort(sorted.begin(), sorted.end(), [](Device *a, Device *b) {
        return std::pair(a->group(), a->label()) < std::pair(b->group(), b->label());
    });

    out << QStringLiteral("%1  %2  %3  %4  %5  %6  %7  %8\n")
               .arg("Label", -20).arg("Group", -16).arg("Serial", -17).arg("Address", -15)
               .arg("Product", -26).arg("FW", -5).arg("dBm", 4).arg("State");
    for (Device *d : sorted) {
        QString state = !d->online() ? QStringLiteral("not responding")
                      : !d->powered() ? QStringLiteral("off")
                      : QStringLiteral("on %1%  %2")
                            .arg(qRound(d->brightness() * 100))
                            .arg(d->saturation() > 0.05 ? QStringLiteral("%1°").arg(qRound(d->hue()))
                                                        : QStringLiteral("%1K").arg(d->kelvin()));
        out << QStringLiteral("%1  %2  %3  %4  %5  %6  %7  %8\n")
                   .arg(d->label().left(20), -20).arg(d->group().left(16), -16).arg(d->serialString(), -17)
                   .arg(QStringLiteral("%1").arg(d->address()), -15).arg(d->productName().left(26), -26)
                   .arg(d->firmware(), -5).arg(d->rssi() ? QString::number(d->rssi()) : QStringLiteral("?"), 4)
                   .arg(state);
    }
    out << sorted.size() << " device(s)\n";
    out.flush();
}

Device *resolve(DeviceManager &manager, const QString &name)
{
    if (Device *d = manager.find(name))
        return d;
    QList<Device *> matches;
    for (Device *d : manager.devices()) {
        if (d->label().compare(name, Qt::CaseInsensitive) == 0)
            matches << d;
    }
    if (matches.size() > 1)
        err << "\"" << name << "\" matches " << matches.size() << " devices; use the serial instead.\n";
    return matches.size() == 1 ? matches.first() : nullptr;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("lumen-cli"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Discover and control LIFX devices on the LAN."));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("command"), QStringLiteral("discover | hub | power <label|serial> on|off"));
    QCommandLineOption wait(QStringLiteral("wait"), QStringLiteral("Seconds to listen for devices (default 3)."),
                            QStringLiteral("seconds"), QStringLiteral("3"));
    QCommandLineOption scan(QStringLiteral("scan"), QStringLiteral("Extra unicast target: host[:port[-port]]."),
                            QStringLiteral("target"));
    QCommandLineOption noBroadcast(QStringLiteral("no-broadcast"), QStringLiteral("Only probe --scan targets."));
    parser.addOptions({ wait, scan, noBroadcast });
    parser.process(app);

    const QStringList args = parser.positionalArguments();
    const QString command = args.value(0, QStringLiteral("discover"));
    if (command != QLatin1String("discover") && command != QLatin1String("hub")
        && !(command == QLatin1String("power") && args.size() == 3)) {
        parser.showHelp(2);
    }

    // What Lumen sees of Lumen Hub: whether it's there, and whether it keeps scenes.
    if (command == QLatin1String("hub")) {
        HubLink hub(true, QDir::temp().filePath(QStringLiteral("lumen-cli-hub-qos.xml")));
        QTimer::singleShot(qMax(1, parser.value(wait).toInt()) * 1000, &app, [&] {
            out << "status: " << hub.status() << "\nconnected: " << hub.connected() << "\nlights: " << hub.deviceCount()
                << "\nkeeps scenes: " << hub.keepsScenes() << "\nscenes: " << hub.scenes().size()
                << "\nschedules: " << hub.schedules().size() << Qt::endl;
            app.quit();
        });
        return app.exec();
    }

    lifx::LanClient client;
    if (!client.bind()) {
        err << "Couldn't open a UDP socket.\n";
        return 1;
    }
    lifx::Discovery discovery(&client);
    discovery.setBroadcastEnabled(!parser.isSet(noBroadcast));
    for (const QString &target : parser.values(scan)) {
        const auto endpoints = lifx::Discovery::parseScanTarget(target);
        if (endpoints.isEmpty()) {
            err << "Can't read scan target \"" << target << "\". Use host, host:port or host:first-last.\n";
            return 2;
        }
        for (const auto &e : endpoints)
            discovery.addScanTarget(e);
    }
    DeviceManager manager(&client, &discovery);
    manager.setLanDirect(true);
    discovery.start();

    const int waitMs = qMax(1, parser.value(wait).toInt()) * 1000;
    QTimer::singleShot(waitMs, &app, [&] {
        if (command == QLatin1String("discover")) {
            printTable(manager.devices());
            app.quit();
            return;
        }

        Device *d = resolve(manager, args.at(1));
        if (!d) {
            err << "No device called \"" << args.at(1) << "\" answered.\n";
            app.exit(1);
            return;
        }
        out << d->label() << " (" << d->address() << ") → " << args.at(2) << Qt::flush;
        // Reliable: exit once the light reports the new state, or the deadline passes.
        QObject::connect(&manager, &DeviceManager::requestSettled, &app, [&](Device *, bool confirmed) {
            out << (confirmed ? "  confirmed" : "  NOT confirmed") << Qt::endl;
            app.exit(confirmed ? 0 : 1);
        });
        manager.setPower(d->serialString(), args.at(2) == QLatin1String("on"));
    });

    return app.exec();
}
