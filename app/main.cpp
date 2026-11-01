#include "Config.h"
#include "devices/DeviceListModel.h"
#include "devices/DeviceManager.h"
#include "devices/RoomListModel.h"
#include "lifx/Discovery.h"
#include "lifx/LanClient.h"
#include "integrations/AttGateway.h"
#include "lifx/PacketLog.h"
#include "scenes/SceneStore.h"
#include "SetupCodes.h"
#include "SetupSession.h"
#include "WifiScanner.h"

#include <QCommandLineParser>
#include <QDirIterator>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QQuickWindow>
#include <QTimer>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("Lumen"));
    QGuiApplication::setOrganizationName(QStringLiteral("Federated Designs"));
    QGuiApplication::setOrganizationDomain(QStringLiteral("federateddesigns.com"));

    // Development: --sandbox keeps settings, scenes and logs apart from the real ones. Checked
    // before anything reads them.
    if (QCoreApplication::arguments().contains(QStringLiteral("--sandbox"))) {
        QStandardPaths::setTestModeEnabled(true);
        QGuiApplication::setOrganizationName(QStringLiteral("Federated Designs Sandbox"));
    }

    QCommandLineParser parser;
    parser.addHelpOption();
    QCommandLineOption scan(QStringLiteral("scan"), QStringLiteral("Extra unicast target: host[:port[-port]]."),
                            QStringLiteral("target"));
    QCommandLineOption noBroadcast(QStringLiteral("no-broadcast"), QStringLiteral("Only probe --scan targets."));
    QCommandLineOption section(QStringLiteral("section"), QStringLiteral("Start in section n (0 Home … 4 Settings)."),
                               QStringLiteral("n"), QStringLiteral("0"));
    QCommandLineOption screenshot(QStringLiteral("screenshot"),
                                  QStringLiteral("Development: save the window to this PNG after 4 s, then quit."),
                                  QStringLiteral("file"));
    QCommandLineOption screenshotDelay(QStringLiteral("screenshot-delay"),
                                       QStringLiteral("Development: wait this long before the screenshot."),
                                       QStringLiteral("ms"), QStringLiteral("4000"));
    QCommandLineOption size(QStringLiteral("size"), QStringLiteral("Window size, WxH."), QStringLiteral("WxH"));
    QCommandLineOption sandbox(QStringLiteral("sandbox"), QStringLiteral("Development: keep settings and data apart from the real ones."));
    parser.addOptions({ scan, noBroadcast, section, screenshot, screenshotDelay, size, sandbox });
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

    lumen::Config config(true);   // saved settings, editable on the Settings screen
    lumen::DeviceManager manager(&client, &discovery, &config);
    lumen::DeviceListModel devices(&manager);
    lumen::RoomListModel rooms(&manager);
    lumen::lifx::PacketLog packetLog(&client, &config);
    lumen::WifiScanner wifi(&manager, &config);
    lumen::AttGateway gateway(&config, true);
    lumen::SetupSession setup(&manager, &discovery, &client, &config);
    lumen::SceneStore scenes(&manager, QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                                           + QStringLiteral("/scenes.json"));
    lumen::SetupCodes setupCodes(lumen::SecretStore::system(QStringLiteral("com.federateddesigns.lumen.setup-codes")), true);
    QObject::connect(&manager, &lumen::DeviceManager::deviceAdded, &setupCodes,
                     [&](lumen::Device *d) { setupCodes.adopt(d->serialString()); });

    // The mockup's typefaces, bundled so every platform looks the same.
    for (QDirIterator it(QStringLiteral(":/lumen/fonts"), { QStringLiteral("*.ttf") }); it.hasNext();) {
        if (QFontDatabase::addApplicationFont(it.next()) < 0)
            qWarning("Lumen couldn't load font %s", qPrintable(it.filePath()));
    }

    // Basic is the most restylable built-in style; all visuals come from Theme.qml.
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QQmlApplicationEngine engine;
    if (QObject *backends = engine.singletonInstance<QObject *>("LumenApp", "App")) {
        backends->setProperty("config", QVariant::fromValue(&config));
        backends->setProperty("manager", QVariant::fromValue(&manager));
        backends->setProperty("devices", QVariant::fromValue(&devices));
        backends->setProperty("rooms", QVariant::fromValue(&rooms));
        backends->setProperty("packetLog", QVariant::fromValue(&packetLog));
        backends->setProperty("discovery", QVariant::fromValue(&discovery));
        backends->setProperty("wifi", QVariant::fromValue(&wifi));
        backends->setProperty("gateway", QVariant::fromValue(&gateway));
        backends->setProperty("setupCodes", QVariant::fromValue(&setupCodes));
        backends->setProperty("setup", QVariant::fromValue(&setup));
        backends->setProperty("scenes", QVariant::fromValue(&scenes));
    }
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    QVariantMap initial{ { QStringLiteral("section"), parser.value(section).toInt() } };
    if (const QStringList wh = parser.value(size).split(QLatin1Char('x')); wh.size() == 2) {
        initial.insert(QStringLiteral("width"), wh[0].toInt());
        initial.insert(QStringLiteral("height"), wh[1].toInt());
    }
    engine.setInitialProperties(initial);
    engine.loadFromModule("LumenApp", "Main");

    if (parser.isSet(screenshot)) {
        QTimer::singleShot(parser.value(screenshotDelay).toInt(), &app, [&] {
            auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
            const QImage image = window ? window->grabWindow() : QImage();
            if (!image.save(parser.value(screenshot)))
                qWarning("Couldn't save a %dx%d screenshot to %s", image.width(), image.height(),
                         qPrintable(parser.value(screenshot)));
            app.quit();
        });
    }

    discovery.start();
    return app.exec();
}
