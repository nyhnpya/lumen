#include "Activity.h"
#include "Config.h"
#include "devices/DeviceListModel.h"
#include "devices/DeviceManager.h"
#include "audit/Audit.h"
#include "devices/KnownDevices.h"
#include "hub/HubLink.h"
#include "HomeLocation.h"
#include "devices/LookCopier.h"
#include "devices/RoomListModel.h"
#include "lifx/Discovery.h"
#include "lifx/LanClient.h"
#include "integrations/AttGateway.h"
#include "lifx/PacketLog.h"
#include "scenes/SceneStore.h"
#include "SetupCodes.h"
#include "SetupSession.h"
#include "Dock.h"
#include "LifxCloud.h"
#include "WifiScanner.h"

#include <QCommandLineParser>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QQuickWindow>
#include <QSettings>
#include <QTimer>

int main(int argc, char *argv[])
{
    // Wall panel: Qt's on-screen keyboard, drawn inside Lumen's window (PanelKeyboard.qml) rather
    // than a window of its own. Chosen before the application starts, as Qt requires.
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--panel") == 0) {
            qputenv("QT_IM_MODULE", "qtvirtualkeyboard");
            qputenv("QT_VIRTUALKEYBOARD_DESKTOP_DISABLE", "1");
        }
    }
    QGuiApplication app(argc, argv);
    // "Lumen" is the name settings and app data are filed under (kept, so nothing moves); people see
    // "Lumen Home", one of the Lumen system's parts beside Lumen Hub and Lumen Agent.
    QGuiApplication::setApplicationName(QStringLiteral("Lumen"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Lumen Home"));
    QGuiApplication::setOrganizationName(QStringLiteral("Federated Designs"));
    // "0.1.0 (build 3)"; a development build is build 0.
    QGuiApplication::setApplicationVersion(QStringLiteral(LUMEN_VERSION " (build %1)").arg(LUMEN_BUILD));
    QGuiApplication::setOrganizationDomain(QStringLiteral("federateddesigns.com"));
    // macOS takes the Dock icon from the bundle's lumen.icns; elsewhere windows use this.
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/lumen/lumen.png")));

    // Development: --sandbox keeps settings, scenes and logs apart from the real ones. Checked
    // before anything reads them.
    const bool sandboxed = QCoreApplication::arguments().contains(QStringLiteral("--sandbox"));
    // Keychain entries too, so a sandboxed run never sees the real LIFX token or setup codes.
    const QString keychain = sandboxed ? QStringLiteral(".sandbox") : QString();
    if (sandboxed) {
        QStandardPaths::setTestModeEnabled(true);
        QGuiApplication::setOrganizationName(QStringLiteral("Federated Designs Sandbox"));
        // macOS names the settings file after the domain, not the organization.
        QGuiApplication::setOrganizationDomain(QStringLiteral("sandbox.federateddesigns.com"));
        // And away from the home's Lumen Hub, so sandbox scenes and schedules never reach it. A
        // sandbox can still be pointed at a hub on purpose, in its own Settings.
        QSettings settings;
        if (!settings.contains(QStringLiteral("hub/domain")))
            settings.setValue(QStringLiteral("hub/domain"), lumen::HubLink::kSandboxDomain);
    }

    QCommandLineParser parser;
    parser.addHelpOption();
    QCommandLineOption scan(QStringLiteral("scan"), QStringLiteral("Extra unicast target: host[:port[-port]]."),
                            QStringLiteral("target"));
    QCommandLineOption noBroadcast(QStringLiteral("no-broadcast"), QStringLiteral("Only probe --scan targets."));
    QCommandLineOption lan(QStringLiteral("lan"), QStringLiteral("Engineering: also look for the lights on the local network and drive "
                                                                 "them directly while Lumen Hub isn't connected (the Workbench). "
                                                                 "Otherwise Lumen reaches the lights only through the hub over DDS."));
    QCommandLineOption section(QStringLiteral("section"), QStringLiteral("Start in section n (0 Home, 1 Lights, 2 Climate, 3 Media, 4 Energy, 5 More, 6 Scenes … 10 Audit, 11 Computers)."),
                               QStringLiteral("n"), QStringLiteral("0"));
    QCommandLineOption screenshot(QStringLiteral("screenshot"),
                                  QStringLiteral("Development: save the window to this PNG after 4 s, then quit."),
                                  QStringLiteral("file"));
    QCommandLineOption screenshotDelay(QStringLiteral("screenshot-delay"),
                                       QStringLiteral("Development: wait this long before the screenshot."),
                                       QStringLiteral("ms"), QStringLiteral("4000"));
    QCommandLineOption size(QStringLiteral("size"), QStringLiteral("Window size, WxH."), QStringLiteral("WxH"));
    QCommandLineOption fullScreen(QStringLiteral("fullscreen"), QStringLiteral("Fill the screen, as a wall panel does."));
    QCommandLineOption panel(QStringLiteral("panel"), QStringLiteral("Wall panel: full screen, an on-screen keyboard, "
                                                                     "and the engineering tools folded away in More."));
    QCommandLineOption sandbox(QStringLiteral("sandbox"), QStringLiteral("Development: keep settings and data apart from the real ones."));
    QCommandLineOption scheduleEditor(QStringLiteral("schedule-editor"), QStringLiteral("Development: open the schedule editor with a sample."));
    parser.addOptions({ scan, noBroadcast, lan, section, screenshot, screenshotDelay, size, fullScreen, panel, sandbox, scheduleEditor });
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
    // Lumen reaches the lights through Lumen Hub over DDS, or not at all. Only the engineering --lan (or --scan)
    // also looks for them on the local network and drives them directly while the hub isn't connected.
    const bool lanDirect = parser.isSet(lan) || parser.isSet(scan);
    lumen::DeviceManager manager(&client, &discovery, &config);
    manager.setLanDirect(lanDirect);
    // Lumen Hub over Nexus DDS: while it's there, Lumen shows and drives the lights through it.
    lumen::HubLink hub(true, QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                                 + QStringLiteral("/hub-qos.xml"));
    hub.setConfig(&config);
    manager.setHub(&hub);
#if defined(Q_OS_IOS)
    // iPadOS pauses Lumen in the background. Back in front after more than a few seconds: open the
    // hub link again. The log line is what `devicectl device process launch --console` shows.
    QElapsedTimer away;
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &hub,
                     [&hub, &away](Qt::ApplicationState state) {
                         if (state != Qt::ApplicationActive) {
                             if (!away.isValid())
                                 away.start();
                         } else if (away.isValid()) {
                             if (away.elapsed() > 5000)
                                 hub.resume();
                             away.invalidate();
                         }
                     });
    QObject::connect(&hub, &lumen::HubLink::statusChanged, &hub,
                     [&hub] { qInfo("hub: %s %s", qPrintable(hub.status()), qPrintable(hub.address())); });
#endif
    lumen::HomeLocation homeLocation;   // for sunrise and sunset schedules, when asked
    // Lights found in earlier runs, so ones switched off at the wall still show in their rooms.
    lumen::KnownDevices known(&manager, QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                                            + QStringLiteral("/devices.json"));
    lumen::DeviceListModel devices(&manager);
    lumen::RoomListModel rooms(&manager);
    lumen::LookCopier copier(&manager);
    lumen::lifx::PacketLog packetLog(&client, &config);
    lumen::WifiScanner wifi(&manager, &config);
    lumen::AttGateway gateway(&config, true);
    lumen::SetupSession setup(&manager, &discovery, &client, &config);
    // Scenes live on Lumen Hub; scenes.json is from before it kept them, handed over once.
    lumen::SceneStore scenes(&manager, &hub, QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                                                 + QStringLiteral("/scenes.json"));
    // LIFX Cloud: the token lives in the Keychain, so Lumen signs in by itself at every launch.
    lumen::LifxCloud cloud(lumen::SecretStore::system(QStringLiteral("com.federateddesigns.lumen.lifx-cloud") + keychain), &config);
    const auto importCloudScenes = [&] {
        QList<lumen::SceneStore::ImportedScene> imported;
        for (const auto &s : cloud.scenes()) {
            lumen::SceneStore::ImportedScene in{ s.uuid, s.name, s.updated, {} };
            for (const auto &st : s.states)
                in.states.append({ st.selector, st.fields, st.powered, st.hue, st.saturation, st.brightness, st.kelvin });
            imported << in;
        }
        scenes.setCloudScenes(imported);
    };
    QObject::connect(&cloud, &lumen::LifxCloud::scenesUpdated, &scenes, importCloudScenes);
    // Scenes name lights by serial; once discovery settles after lights come or go, match the
    // cloud's scenes again (one re-match, however many lights changed).
    QTimer rematch;
    rematch.setSingleShot(true);
    rematch.setInterval(2000);
    QObject::connect(&rematch, &QTimer::timeout, &scenes, [&] {
        if (cloud.sceneCount() > 0)
            importCloudScenes();
    });
    QObject::connect(&manager, &lumen::DeviceManager::countChanged, &rematch, qOverload<>(&QTimer::start));
    lumen::SetupCodes setupCodes(lumen::SecretStore::system(QStringLiteral("com.federateddesigns.lumen.setup-codes") + keychain), true);
    QObject::connect(&manager, &lumen::DeviceManager::deviceAdded, &setupCodes,
                     [&](lumen::Device *d) { setupCodes.adopt(d->serialString()); });

    // Lumen keeps running in the menu bar when its window is closed; Quit is in the menu bar panel.
    lumen::Dock dock;
    QGuiApplication::setQuitOnLastWindowClosed(false);

    lumen::Audit audit(&manager);
    audit.setCloudStatus([&cloud](const QString &serial) { return cloud.status(serial); });
    audit.setHasSetupCode([&setupCodes](const QString &serial) { return setupCodes.has(serial); });
    QObject::connect(&cloud, &lumen::LifxCloud::changed, &audit, &lumen::Audit::scheduleUpdate);
    QObject::connect(&setupCodes, &lumen::SetupCodes::changed, &audit, &lumen::Audit::scheduleUpdate);

    // The mockup's typefaces, bundled so every platform looks the same.
    for (QDirIterator it(QStringLiteral(":/lumen/fonts"), { QStringLiteral("*.ttf") }); it.hasNext();) {
        if (QFontDatabase::addApplicationFont(it.next()) < 0)
            qWarning("Lumen couldn't load font %s", qPrintable(it.filePath()));
    }

    // Basic is the most restylable built-in style; all visuals come from Theme.qml.
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    lumen::Activity activity;

    QQmlApplicationEngine engine;
    if (QObject *backends = engine.singletonInstance<QObject *>("LumenApp", "App")) {
        backends->setProperty("config", QVariant::fromValue(&config));
        backends->setProperty("manager", QVariant::fromValue(&manager));
        backends->setProperty("devices", QVariant::fromValue(&devices));
        backends->setProperty("rooms", QVariant::fromValue(&rooms));
        backends->setProperty("copier", QVariant::fromValue(&copier));
        backends->setProperty("packetLog", QVariant::fromValue(&packetLog));
        backends->setProperty("discovery", QVariant::fromValue(&discovery));
        backends->setProperty("wifi", QVariant::fromValue(&wifi));
        backends->setProperty("gateway", QVariant::fromValue(&gateway));
        backends->setProperty("setupCodes", QVariant::fromValue(&setupCodes));
        backends->setProperty("setup", QVariant::fromValue(&setup));
        backends->setProperty("scenes", QVariant::fromValue(&scenes));
        backends->setProperty("cloud", QVariant::fromValue(&cloud));
        backends->setProperty("audit", QVariant::fromValue(&audit));
        backends->setProperty("dock", QVariant::fromValue(&dock));
        backends->setProperty("hub", QVariant::fromValue(&hub));
        backends->setProperty("location", QVariant::fromValue(&homeLocation));
        backends->setProperty("activity", QVariant::fromValue(&activity));
    }
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    QVariantMap initial{ { QStringLiteral("section"), parser.value(section).toInt() } };
    if (const QStringList wh = parser.value(size).split(QLatin1Char('x')); wh.size() == 2) {
        initial.insert(QStringLiteral("width"), wh[0].toInt());
        initial.insert(QStringLiteral("height"), wh[1].toInt());
    }
    if (parser.isSet(panel))
        initial.insert(QStringLiteral("panel"), true);
    engine.setInitialProperties(initial);
    engine.loadFromModule("LumenApp", "Main");
    if (parser.isSet(fullScreen) || parser.isSet(panel)) {
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0)))
            window->showFullScreen();
    }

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

    if (lanDirect)
        discovery.start();
    return app.exec();
}
