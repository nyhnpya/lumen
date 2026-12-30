// Lumen through Lumen Hub, end to end: a real lumen-hub drives a simulated bulb on 127.0.0.1, and
// Lumen's HubLink and DeviceManager talk to it over Nexus DDS on a test domain.
//
// Needs the hub: LUMEN_HUB_BINARY=/path/to/lumen-hub. Skipped without it.

#include "FakeBulb.h"
#include "devices/DeviceManager.h"
#include "hub/HubLink.h"
#include "scenes/SceneStore.h"
#include "lifx/Discovery.h"
#include "lifx/LanClient.h"

#include <QDateTime>
#include <QFile>
#include <QSignalSpy>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using namespace lumen;
using namespace lumen::lifx;

namespace {
constexpr int kTestDomain = 199;   // apart from the real home's
}

class TestHub : public QObject
{
    Q_OBJECT

private slots:
    void relayAddress();
    void throughTheHub();
};

// The relay typed in Settings: used only when it is an address (or a host name) and a port.
void TestHub::relayAddress()
{
    QTemporaryDir data;
    QVERIFY(data.isValid());
    HubLink link(false, data.filePath(QStringLiteral("hub-qos.xml")));
    link.setEnabled(false);   // no domain joined: only the setting is under test

    const struct { const char *text; bool used; } cases[] = {
        { "", false },
        { "203.0.113.7:7600", true },
        { "relay.example.net:7600", true },
        { "203.0.113.07:7600", false },    // a leading zero
        { "203.0.256.7:7600", false },
        { "203.0.113:7600", false },       // three numbers
        { "203.0.113.7", false },         // no port
        { "203.0.113.7:0", false },
        { "203.0.113.7:70000", false },
        { "relay_example:7600", false },
        { " 203.0.113.7:7600 ", true },   // spaces around are dropped
    };
    for (const auto &c : cases) {
        link.setRelay(QString::fromLatin1(c.text));
        QVERIFY2(link.viaRelay() == c.used, c.text);
        QVERIFY2(link.relayError().isEmpty() == (c.used || !*c.text), c.text);
    }
}

void TestHub::throughTheHub()
{
    const QString binary = qEnvironmentVariable("LUMEN_HUB_BINARY");
    if (binary.isEmpty())
        QSKIP("set LUMEN_HUB_BINARY to a lumen-hub build to run this");
    if (!hub::Bus::available())
        QSKIP("this build has no Nexus DDS");

    const Serial serial{ 0xd0, 0x73, 0xd5, 0x00, 0x00, 0x42 };
    const QString serialText = serialToString(serial);
    sim::FakeBulb bulb(serial);
    bulb.state().label = QStringLiteral("Hub Bulb");
    bulb.state().group = Membership{ QByteArray(16, '\x11'), QStringLiteral("Hub Room"), 1 };
    QVERIFY(bulb.bind());

    QTemporaryDir data;
    QVERIFY(data.isValid());
    QProcess hubProcess;
    hubProcess.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    hubProcess.start(binary, { QStringLiteral("--insecure"), QStringLiteral("--listen"), QStringLiteral("127.0.0.1:0"),
                               QStringLiteral("--no-broadcast"), QStringLiteral("--scan"),
                               QStringLiteral("127.0.0.1:%1").arg(bulb.endpoint().port), QStringLiteral("--dds-domain"),
                               QString::number(kTestDomain), QStringLiteral("--data"), data.path() });
    QVERIFY(hubProcess.waitForStarted());

    LanClient client;
    QVERIFY(client.bind());
    Discovery discovery(&client);
    discovery.setBroadcastEnabled(false);
    DeviceManager manager(&client, &discovery);
    HubLink link(false, data.filePath(QStringLiteral("hub-qos.xml")));
    link.setDomain(kTestDomain);
    manager.setHub(&link);
    QVERIFY(link.loading());   // joined; the home hasn't come yet

    // The hub finds the bulb and publishes it; Lumen goes through the hub and shows it.
    QTRY_VERIFY_WITH_TIMEOUT(manager.viaHub(), 30000);
    QVERIFY(!link.loading());
    Device *d = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT((d = manager.find(serialText)) && d->group() == QStringLiteral("Hub Room"), 15000);
    QCOMPARE(d->label(), QStringLiteral("Hub Bulb"));
    QVERIFY(d->online());
    QVERIFY(d->powered());

    // A change goes to the hub as a command: pending here, delivered by the hub, then settled.
    manager.setPower(serialText, false);
    QVERIFY(d->powerPending());
    QVERIFY(!d->targetPowered());
    QTRY_VERIFY_WITH_TIMEOUT(!bulb.state().powered, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!d->powered() && !d->powerPending(), 10000);

    manager.setBrightness(serialText, 0.25);
    QTRY_VERIFY_WITH_TIMEOUT(std::abs(int(bulb.state().color.brightness) - 16384) < 700, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!d->colorPending() && std::abs(d->brightness() - 0.25) < 0.01, 10000);
    QVERIFY(d->lastFailure().isEmpty());

    // Automations: the home's place, then a schedule; the hub keeps them and publishes when it
    // runs next.
    QVERIFY(link.setPlace(41.8781, -87.6298, QStringLiteral("America/Chicago"), QStringLiteral("Chicago, IL")));
    QTRY_VERIFY_WITH_TIMEOUT(link.place().value(QStringLiteral("known")).toBool(), 10000);
    QVERIFY(link.place().value(QStringLiteral("sunset")).toDouble() > 0);
    const QString id = HubLink::newScheduleId();
    QVERIFY(link.saveSchedule({ { QStringLiteral("id"), id },
                                { QStringLiteral("name"), QStringLiteral("Evening") },
                                { QStringLiteral("days"), 0x7F },
                                { QStringLiteral("atKind"), QStringLiteral("sunset") },
                                { QStringLiteral("atMinutes"), -20 },
                                { QStringLiteral("turnOn"), true },
                                { QStringLiteral("brightness"), 0.4 },
                                { QStringLiteral("targets"), QStringList{ QStringLiteral("lifx-") + QString::fromLatin1(QByteArray(16, '\x11').toHex()) } },
                                { QStringLiteral("offAfterMinutes"), 240 } }));
    QTRY_VERIFY_WITH_TIMEOUT(link.schedules().size() == 1, 10000);
    const QVariantMap saved = link.schedules().first().toMap();
    QCOMPARE(saved.value(QStringLiteral("name")).toString(), QStringLiteral("Evening"));
    QCOMPARE(saved.value(QStringLiteral("atKind")).toString(), QStringLiteral("sunset"));
    QCOMPARE(saved.value(QStringLiteral("offAfterMinutes")).toInt(), 240);
    const double nextOn = saved.value(QStringLiteral("nextOn")).toDouble();
    QVERIFY(nextOn > QDateTime::currentMSecsSinceEpoch() && nextOn < QDateTime::currentMSecsSinceEpoch() + 26.0 * 3600000);
    QVERIFY(link.removeSchedule(id));
    QTRY_VERIFY_WITH_TIMEOUT(link.schedules().isEmpty(), 10000);

    // The hub's own settings (model 2.6), each with its description, more of them than databus reads at
    // once (64). A change goes to the hub, which checks it: taken, it shows; refused, it says why.
    const auto hubSetting = [&link](const QString &name) {
        for (const QVariant &v : link.hubSettings())
            if (v.toMap().value(QStringLiteral("name")).toString() == name)
                return v.toMap();
        return QVariantMap();
    };
    QTRY_VERIFY_WITH_TIMEOUT(link.hubSettings().size() >= 66, 15000);
    QCOMPARE(hubSetting(QStringLiteral("pollIntervalMs")).value(QStringLiteral("value")).toInt(), 5000);
    QCOMPARE(hubSetting(QStringLiteral("pollIntervalMs")).value(QStringLiteral("unit")).toString(), QStringLiteral("ms"));
    QCOMPARE(hubSetting(QStringLiteral("receiverAddress")).value(QStringLiteral("applies")).toString(),
             QStringLiteral("nextStart"));
    QCOMPARE(hubSetting(QStringLiteral("mail.security")).value(QStringLiteral("choices")).toStringList(),
             QStringList({ QStringLiteral("ssl"), QStringLiteral("starttls") }));
    QVERIFY(link.setHubSetting(QStringLiteral("pollIntervalMs"), 4000));
    QTRY_COMPARE_WITH_TIMEOUT(hubSetting(QStringLiteral("pollIntervalMs")).value(QStringLiteral("value")).toInt(), 4000, 10000);
    QVERIFY(link.setHubSetting(QStringLiteral("pollIntervalMs"), 100));
    QTRY_VERIFY_WITH_TIMEOUT(!hubSetting(QStringLiteral("pollIntervalMs")).value(QStringLiteral("error")).toString().isEmpty(),
                             10000);
    QCOMPARE(hubSetting(QStringLiteral("pollIntervalMs")).value(QStringLiteral("value")).toInt(), 4000);
    QVERIFY(link.setHubSetting(QStringLiteral("mail.to"), QStringLiteral("a@example.com, b@example.org")));
    QTRY_COMPARE_WITH_TIMEOUT(hubSetting(QStringLiteral("mail.to")).value(QStringLiteral("value")).toString(),
                              QStringLiteral("a@example.com, b@example.org"), 10000);
    QVERIFY(!link.setHubSetting(QStringLiteral("noSuchSetting"), 1));

    // Scenes live on the hub. An old file of scenes is handed over and set aside once the hub has
    // them; then a capture, a rename, applying one, and removing them.
    {
        const QString oldFile = data.filePath(QStringLiteral("old-scenes.json"));
        QFile file(oldFile);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({"version":1,"scenes":[{"id":"old-1","name":"From before","fadeMs":0,
            "created":"2026-01-02T03:04:05","lights":[{"serial":"d0:73:d5:00:00:42","label":"Hub Bulb","room":"Hub Room",
            "on":true,"hsbk":[43690,65535,52428,3500],"fields":31}]},
            {"id":"cloud:x","cloudId":"x","name":"Cloud's","lights":[]}]})");
        file.close();

        SceneStore scenes(&manager, &link, oldFile);
        QTRY_VERIFY_WITH_TIMEOUT(scenes.canSave(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(scenes.scene(QStringLiteral("old-1")), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(!QFile::exists(oldFile) && QFile::exists(oldFile + QStringLiteral(".moved-to-hub")), 10000);
        QCOMPARE(scenes.scene(QStringLiteral("old-1"))->name, QStringLiteral("From before"));
        QCOMPARE(scenes.scene(QStringLiteral("old-1"))->lights.first().color.hue, quint16(43690));
        QVERIFY(!scenes.scene(QStringLiteral("cloud:x")));   // the cloud's own aren't handed over

        // Captured by the hub from what the bulb reports now (off, 25%).
        const QString captured = scenes.capture(QStringLiteral("Dim"), { QString::fromLatin1(QByteArray(16, '\x11').toHex()) }, 0);
        QVERIFY(!captured.isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(scenes.scene(captured), 10000);
        QCOMPARE(scenes.scene(captured)->lights.size(), 1);
        QCOMPARE(scenes.scene(captured)->lights.first().serial, serialText);
        QVERIFY(!scenes.scene(captured)->lights.first().powered);
        QCOMPARE(scenes.count(), 2);

        scenes.rename(captured, QStringLiteral("Dim and off"));
        QTRY_COMPARE_WITH_TIMEOUT(scenes.scene(captured)->name, QStringLiteral("Dim and off"), 10000);
        QCOMPARE(scenes.scene(captured)->lights.size(), 1);

        // Applying through the hub: the bulb comes on in blue, and the progress adds up.
        QSignalSpy applied(&scenes, &SceneStore::applied);
        scenes.apply(QStringLiteral("old-1"));
        QTRY_COMPARE_WITH_TIMEOUT(applied.size(), 1, 15000);
        QCOMPARE(applied.first().at(1).toInt(), 1);
        QVERIFY(bulb.state().powered);
        QVERIFY(std::abs(int(bulb.state().color.hue) - 43690) < 200);

        scenes.remove(captured);
        scenes.remove(QStringLiteral("old-1"));
        QTRY_COMPARE_WITH_TIMEOUT(scenes.count(), 0, 10000);
    }

    // The hub goes: Lumen is no longer through it (and, without --lan, reaches no light at all).
    hubProcess.terminate();
    QVERIFY(hubProcess.waitForFinished(10000));
    QTRY_VERIFY_WITH_TIMEOUT(!manager.viaHub(), 60000);
    QVERIFY(!link.loading());   // the hub going later isn't "loading": the lights it sent are still known
}

QTEST_GUILESS_MAIN(TestHub)
#include "tst_hub.moc"
