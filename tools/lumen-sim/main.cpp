// Runs a houseful of simulated LIFX bulbs on localhost, for developing the UI without
// flicking real lights. Point Lumen or lumen-cli at it with the --scan line it prints.

#include "FakeBulb.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QTextStream>

using namespace lumen;

namespace {

struct Room
{
    const char *name;
    QList<const char *> bulbs;
};

const QList<Room> kRooms = {
    { "Living Room", { "Floor Lamp", "Sofa Left", "Sofa Right", "Reading Nook", "Bookshelf" } },
    { "Kitchen", { "Pendant 1", "Pendant 2", "Pendant 3", "Island" } },
    { "Primary Bedroom", { "Bedside Left", "Bedside Right", "Ceiling" } },
    { "Office", { "Desk", "Key Light", "Ceiling" } },
    { "Hallway", { "Hallway 1", "Hallway 2", "Stairs" } },
    { "Porch", { "Porch Left", "Porch Right" } },
};

// Stable 16-byte id per name, so groups survive restarts like real ones do.
QByteArray idFor(const QString &name)
{
    return QCryptographicHash::hash(name.toUtf8(), QCryptographicHash::Md5);
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("lumen-sim"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Simulated LIFX bulbs on localhost."));
    parser.addHelpOption();
    QCommandLineOption basePort(QStringLiteral("base-port"), QStringLiteral("First UDP port (default 56701)."),
                                QStringLiteral("port"), QStringLiteral("56701"));
    parser.addOption(basePort);
    parser.process(app);

    const quint16 first = static_cast<quint16>(parser.value(basePort).toUInt());
    QList<sim::FakeBulb *> bulbs;
    quint16 port = first;
    quint8 n = 0;

    for (const Room &room : kRooms) {
        sim::FakeBulb::State roomState;
        roomState.group = { idFor(QString::fromUtf8(room.name)), QString::fromUtf8(room.name), 0 };
        roomState.location = { idFor(QStringLiteral("Home")), QStringLiteral("Home"), 0 };

        for (const char *label : room.bulbs) {
            ++n;
            auto *bulb = new sim::FakeBulb({ 0xd0, 0x73, 0xd5, 0x5a, 0x00, n }, &app);
            if (!bulb->bind(QHostAddress::LocalHost, port)) {
                QTextStream(stderr) << "Port " << port << " is in use. Try --base-port.\n";
                return 1;
            }
            auto &s = bulb->state();
            s = roomState;
            s.label = QString::fromUtf8(label);
            s.powered = n % 3 != 0;
            s.color = n % 4 == 0 ? lifx::Hsbk{ static_cast<quint16>(n * 9000), 45000, 40000, 3500 }
                                 : lifx::Hsbk{ 0, 0, static_cast<quint16>(20000 + n * 2000), 2700 };
            s.signalMilliwatts = n % 7 == 0 ? 1.2e-8f : 1.6e-6f;   // a couple of weak ones
            bulbs << bulb;
            ++port;
        }
    }

    QTextStream(stdout) << "Simulating " << bulbs.size() << " bulbs on 127.0.0.1:" << first << '-' << (port - 1)
                        << "\nConnect with:  --scan 127.0.0.1:" << first << '-' << (port - 1) << Qt::endl;
    return app.exec();
}
