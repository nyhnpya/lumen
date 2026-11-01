#include "devices/DeviceListModel.h"
#include "devices/DeviceManager.h"
#include "lifx/Discovery.h"
#include "lifx/LanClient.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("Lumen"));
    QGuiApplication::setOrganizationName(QStringLiteral("Federated Designs"));
    QGuiApplication::setOrganizationDomain(QStringLiteral("federateddesigns.com"));

    QCommandLineParser parser;
    parser.addHelpOption();
    QCommandLineOption scan(QStringLiteral("scan"), QStringLiteral("Extra unicast target: host[:port[-port]]."),
                            QStringLiteral("target"));
    QCommandLineOption noBroadcast(QStringLiteral("no-broadcast"), QStringLiteral("Only probe --scan targets."));
    parser.addOptions({ scan, noBroadcast });
    parser.process(app);

    lumen::lifx::LanClient client;
    if (!client.bind())
        qWarning("Lumen couldn't open a UDP socket; no devices will be found.");

    lumen::lifx::Discovery discovery(&client);
    discovery.setBroadcastEnabled(!parser.isSet(noBroadcast));
    for (const QString &target : parser.values(scan)) {
        for (const auto &endpoint : lumen::lifx::Discovery::parseScanTarget(target))
            discovery.addScanTarget(endpoint);
    }

    lumen::DeviceManager manager(&client, &discovery);
    lumen::DeviceListModel devices(&manager);

    // Basic is the most restylable built-in style; all visuals come from Theme.qml.
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QQmlApplicationEngine engine;
    engine.setInitialProperties({ { QStringLiteral("manager"), QVariant::fromValue(&manager) },
                                  { QStringLiteral("devices"), QVariant::fromValue(&devices) } });
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    engine.loadFromModule("LumenApp", "Main");

    discovery.start();
    return app.exec();
}
