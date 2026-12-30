#include "FakeBulb.h"
#include "audit/Audit.h"
#include "LifxCloud.h"
#include "SetupCodes.h"
#include "WifiScanner.h"
#include "devices/DeviceListModel.h"
#include "devices/DeviceManager.h"
#include "devices/KnownDevices.h"
#include "devices/LookCopier.h"
#include "devices/RoomListModel.h"
#include "lifx/Color.h"
#include "lifx/Discovery.h"
#include "lifx/LanClient.h"
#include "lifx/PacketLog.h"
#include "integrations/AttGateway.h"
#include "scenes/SceneStore.h"

#include <QtTest>

#include <memory>

using namespace lumen;
using namespace lumen::lifx;

// End-to-end tests of the LAN stack against simulated bulbs on localhost.
class TestLan : public QObject
{
    Q_OBJECT

    struct Rig
    {
        LanClient client;
        Discovery discovery{ &client };
        DeviceManager manager{ &client, &discovery };
        QList<std::shared_ptr<sim::FakeBulb>> bulbs;

        explicit Rig(int count)
        {
            QVERIFY(client.bind());
            manager.setLanDirect(true);             // these tests drive the lights directly
            discovery.setBroadcastEnabled(false);   // keep tests off the real network
            for (int i = 0; i < count; ++i) {
                auto bulb = std::make_shared<sim::FakeBulb>(Serial{ 0xd0, 0x73, 0xd5, 0, 0, quint8(i + 1) });
                QVERIFY(bulb->bind());
                bulb->state().label = QStringLiteral("Bulb %1").arg(i + 1);
                bulb->state().group = { QByteArray(16, char(i % 2 + 1)), i % 2 ? QStringLiteral("Office") : QStringLiteral("Kitchen"), 0 };
                discovery.addScanTarget(bulb->endpoint());
                bulbs << bulb;
            }
        }
    };

    static LanClient::Request lightGet(const sim::FakeBulb &bulb)
    {
        LanClient::Request r;
        r.target = bulb.serial();
        r.endpoint = bulb.endpoint();
        r.type = +MessageType::LightGet;
        return r;
    }

private slots:
    void discoversAndFillsInDetails()
    {
        Rig rig(3);
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.count(), 3);

        Device *d = rig.manager.find(QStringLiteral("d0:73:d5:00:00:02"));
        QVERIFY(d);
        QTRY_COMPARE(d->label(), QStringLiteral("Bulb 2"));
        QTRY_COMPARE(d->group(), QStringLiteral("Office"));
        QTRY_VERIFY(d->product().known);
        QVERIFY(d->supportsColor());
        QTRY_COMPARE(d->firmware(), QStringLiteral("3.90"));
        QTRY_COMPARE(d->rssi(), -58);
    }

    void modelSortsByGroupThenLabel()
    {
        Rig rig(4);
        DeviceListModel model(&rig.manager);
        rig.discovery.start();
        QTRY_COMPARE(model.count(), 4);
        QTRY_COMPARE(model.index(3).data(DeviceListModel::GroupRole).toString(), QStringLiteral("Office"));

        const QStringList expected{ "Bulb 1", "Bulb 3", "Bulb 2", "Bulb 4" };   // Kitchen, then Office
        QTRY_COMPARE([&] {
            QStringList labels;
            for (int i = 0; i < model.rowCount(); ++i)
                labels << model.index(i).data(DeviceListModel::LabelRole).toString();
            return labels;
        }(), expected);
    }

    void controlReachesTheBulb()
    {
        Rig rig(1);
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.count(), 1);
        const QString serial = rig.manager.devices().first()->serialString();

        rig.manager.setPower(serial, false);
        QTRY_VERIFY(!rig.bulbs.first()->state().powered);

        rig.manager.setColor(serial, 120, 1.0, 0.5, 3500);
        QTRY_COMPARE(rig.bulbs.first()->state().color.hue, quint16(21845));
        QCOMPARE(rig.bulbs.first()->state().color.brightness, quint16(32768));

        rig.manager.setLabel(serial, QStringLiteral("Renamed"));
        QTRY_COMPARE(rig.manager.devices().first()->label(), QStringLiteral("Renamed"));
    }

    void modelFollowsReportedStateNotRequests()
    {
        Rig rig(1);
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.count(), 1);
        Device *d = rig.manager.devices().first();
        QTRY_VERIFY(d->powered());
        const QString serial = d->serialString();

        // Asking is not the same as the light being off: pending until the bulb says so.
        rig.manager.setPower(serial, false);
        QVERIFY(d->powered());
        QVERIFY(d->powerPending());
        QVERIFY(!d->targetPowered());
        QTRY_VERIFY(!d->powerPending());
        QVERIFY(!d->powered());
        QVERIFY(!rig.bulbs.first()->state().powered);
    }

    void reliableDeliversThroughPacketLoss()
    {
        Rig rig(1);
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.count(), 1);
        Device *d = rig.manager.devices().first();
        QTRY_VERIFY(d->powered());
        QSignalSpy settled(&rig.manager, &DeviceManager::requestSettled);

        // More loss than one Set's ack retries can cover: delivery starts a fresh attempt.
        rig.bulbs.first()->dropNext(4);
        rig.manager.setPower(d->serialString(), false);
        QTRY_VERIFY_WITH_TIMEOUT(!d->powerPending(), 8000);
        QVERIFY(!d->powered());
        QVERIFY(!rig.bulbs.first()->state().powered);
        QVERIFY(d->lastFailure().isEmpty());
        QCOMPARE(settled.size(), 1);
        QCOMPARE(settled.first().at(1).toBool(), true);
    }

    void reliableResendsWhenAckedButNotApplied()
    {
        Rig rig(1);
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.count(), 1);
        Device *d = rig.manager.devices().first();
        QTRY_VERIFY(d->powered());

        // An ack proves the packet arrived, not that the light changed.
        rig.bulbs.first()->setIgnoreSets(true);
        rig.manager.setPower(d->serialString(), false);
        QTest::qWait(800);
        QVERIFY(d->powerPending());
        QVERIFY(d->powered());

        rig.bulbs.first()->setIgnoreSets(false);
        QTRY_VERIFY(!d->powerPending());
        QVERIFY(!d->powered());
    }

    void reliableReportsFailureAtDeadline()
    {
        Rig rig(1);
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.count(), 1);
        Device *d = rig.manager.devices().first();
        QTRY_VERIFY(d->powered());
        QSignalSpy settled(&rig.manager, &DeviceManager::requestSettled);

        rig.bulbs.first()->setIgnoreSets(true);
        rig.manager.setPower(d->serialString(), false, 0, Qos::reliable(1500));
        QVERIFY(!d->targetPowered());
        QTRY_VERIFY_WITH_TIMEOUT(!d->powerPending(), 5000);
        // Back to what the bulb reports, and the row can say so.
        QVERIFY(d->powered());
        QVERIFY(d->targetPowered());
        QCOMPARE(d->lastFailure(), QStringLiteral("Didn't turn off"));
        QCOMPARE(settled.size(), 1);
        QCOMPARE(settled.first().at(1).toBool(), false);
    }

    void newerRequestReplacesOlder()
    {
        Rig rig(1);
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.count(), 1);
        Device *d = rig.manager.devices().first();
        QTRY_VERIFY(d->powered());
        QSignalSpy settled(&rig.manager, &DeviceManager::requestSettled);

        rig.manager.setPower(d->serialString(), false);
        rig.manager.setPower(d->serialString(), true);
        QTRY_VERIFY(!d->powerPending());
        QTest::qWait(500);   // let any delivery of the replaced request run out
        QVERIFY(d->powered());
        QVERIFY(rig.bulbs.first()->state().powered);
        QCOMPARE(settled.size(), 1);
    }

    void bestEffortIsFireAndForget()
    {
        Rig rig(1);
        rig.manager.setPollInterval(200);
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.count(), 1);
        Device *d = rig.manager.devices().first();
        QTRY_VERIFY(d->powered());

        rig.manager.setPower(d->serialString(), false, 0, Qos::bestEffort());
        QVERIFY(!d->powerPending());
        QVERIFY(d->targetPowered());   // nothing is shown until a poll says so
        QTRY_VERIFY(!d->powered());
    }

    void configAppliesLiveAndStaysInRange()
    {
        Rig rig(1);
        Config *config = rig.manager.config();
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.count(), 1);
        Device *d = rig.manager.devices().first();
        QTRY_VERIFY(d->powered());

        // The QML-facing control picks up the configured deadline.
        config->setValue(Config::ReliableDeadlineMs, 1000);
        rig.bulbs.first()->setIgnoreSets(true);
        QElapsedTimer t;
        t.start();
        rig.manager.setPower(d->serialString(), false);
        QTRY_VERIFY_WITH_TIMEOUT(!d->powerPending(), 4000);
        QVERIFY2(t.elapsed() < 3000, qPrintable(QString::number(t.elapsed())));
        QVERIFY(!d->lastFailure().isEmpty());

        config->setValue(Config::MinMessageGapMs, 0);   // below the 10 ms floor
        QCOMPARE(config->value(Config::MinMessageGapMs), 10);
        QCOMPARE(config->value(QStringLiteral("pollIntervalMs")), 5000);
        config->resetAll();
        QCOMPARE(config->value(Config::ReliableDeadlineMs), 10000);
        QCOMPARE(config->fields().size(), int(Config::KeyCount));
    }

    void roomsGroupDevicesWithTotals()
    {
        Rig rig(4);   // Bulb 1, 3 in Kitchen; Bulb 2, 4 in Office
        rig.bulbs[2]->state().powered = false;
        RoomListModel rooms(&rig.manager);
        rig.discovery.start();
        QTRY_COMPARE(rooms.deviceCount(), 4);
        QTRY_COMPARE(rooms.count(), 2);
        QCOMPARE(rooms.room(0)->name(), QStringLiteral("Kitchen"));
        QCOMPARE(rooms.room(1)->name(), QStringLiteral("Office"));

        Room *kitchen = rooms.room(0);
        QTRY_COMPARE(kitchen->count(), 2);
        QTRY_COMPARE(kitchen->onCount(), 1);
        QTRY_COMPARE(kitchen->devices().first()->label(), QStringLiteral("Bulb 1"));
        QTRY_COMPARE(rooms.onCount(), 3);
        QCOMPARE(rooms.litRoomCount(), 2);
    }

    void roomControls()
    {
        Rig rig(4);
        RoomListModel rooms(&rig.manager);
        rig.discovery.start();
        QTRY_COMPARE(rooms.count(), 2);
        Room *kitchen = rooms.room(0);
        QTRY_COMPARE(kitchen->onCount(), 2);
        auto &kitchen1 = rig.bulbs[0]->state(), &kitchen2 = rig.bulbs[2]->state(), &office = rig.bulbs[1]->state();

        rig.manager.setGroupPower(kitchen->groupId(), false);
        QVERIFY(!kitchen->anyTargetOn());
        QTRY_COMPARE(kitchen->onCount(), 0);
        QVERIFY(!kitchen1.powered && !kitchen2.powered && office.powered);

        // Nothing on: brightness turns the room on at that level.
        rig.manager.setGroupBrightness(kitchen->groupId(), 0.4);
        QTRY_COMPARE(kitchen->onCount(), 2);
        QTRY_COMPARE(kitchen1.color.brightness, quint16(26214));
        QTRY_COMPARE(kitchen2.color.brightness, quint16(26214));

        // Something on: only lit lights change.
        rig.manager.setPower(rig.manager.devices().at(0)->serialString(), false);   // discovery order isn't fixed,
        Device *offOne = rig.manager.devices().at(0);                                // so look the bulb up after
        QTRY_VERIFY(!offOne->powered());
        const QString offGroup = offOne->groupId();
        Room *room = rooms.find(offGroup);
        rig.manager.setGroupBrightness(offGroup, 0.9);
        QTRY_VERIFY(!room->devices().isEmpty() && [&] {
            for (Device *d : room->devices())
                if (d != offOne && std::abs(d->brightness() - 0.9) > 0.01)
                    return false;
            return true;
        }());
        QVERIFY(!offOne->powered());
        QVERIFY(std::abs(offOne->brightness() - 0.9) > 0.01);
    }

    void devicesWithoutARoomAreListed()
    {
        Rig rig(3);
        rig.bulbs[2]->state().group = {};   // new or reset: no group at all
        RoomListModel rooms(&rig.manager);
        rig.discovery.start();
        QTRY_COMPARE(rooms.count(), 3);
        Room *none = rooms.room(2);   // after Kitchen and Office
        QCOMPARE(none->groupId(), Device::kNoRoom);
        QVERIFY(!none->assigned());
        QCOMPARE(none->name(), QStringLiteral("Not in a room"));
        QCOMPARE(none->count(), 1);

        // Room controls reach it like any other room.
        rig.manager.setGroupPower(Device::kNoRoom, false);
        QTRY_VERIFY(!rig.bulbs[2]->state().powered);
        QVERIFY(rig.bulbs[0]->state().powered);
    }

    void forgettingAndRediscovering()
    {
        Rig rig(2);
        DeviceListModel list(&rig.manager);
        RoomListModel rooms(&rig.manager);
        rig.discovery.start();
        QTRY_COMPARE(rooms.count(), 2);
        const QString serial = serialToString(rig.bulbs[1]->serial());
        QTRY_VERIFY(rig.manager.find(serial) && !rig.manager.find(serial)->label().isEmpty());

        // Forget it mid-request: its pending delivery must not touch the deleted record.
        rig.bulbs[1]->setIgnoreSets(true);
        rig.manager.setPower(serial, false);
        rig.manager.forget(serial);
        QVERIFY(!rig.manager.find(serial));
        QCOMPARE(list.count(), 1);
        QCOMPARE(rooms.count(), 1);
        QCOMPARE(rooms.deviceCount(), 1);
        QTest::qWait(600);

        // It comes back, freshly read, the next time it's found.
        rig.manager.rescan();
        QTRY_VERIFY(rig.manager.find(serial));
        QTRY_COMPARE(rooms.count(), 2);
        QCOMPARE(list.count(), 2);
    }

    // Scenes come from Lumen Hub (tst_hub captures them there); applying them is Lumen's, over the LAN
    // here: each light ends up as the scene says, and progress adds up.
    void scenesApplyAndReportProgress()
    {
        Rig rig(3);   // Bulb 1, 3 in Kitchen; Bulb 2 in Office
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.devices().size(), 3);
        QTRY_VERIFY([&] {
            const QList<Device *> all = rig.manager.devices();   // one copy: begin and end must match
            return std::all_of(all.begin(), all.end(), [](Device *d) { return !d->label().isEmpty() && !d->roomKey().isEmpty(); });
        }());

        // Evening: Bulb 1 green, Bulb 2 off, Bulb 3 white.
        SceneStore scenes(&rig.manager, nullptr, {});
        SceneStore::Scene evening{ QStringLiteral("evening"), QStringLiteral("Evening"), 0, {}, {}, {} };
        evening.lights << SceneStore::Light{ serialToString(rig.bulbs[0]->serial()), QStringLiteral("Bulb 1"), {}, true,
                                             { 21845, 65535, 40000, 3500 } };
        evening.lights << SceneStore::Light{ serialToString(rig.bulbs[1]->serial()), QStringLiteral("Bulb 2"), {}, false,
                                             { 0, 0, 65535, 2700 } };
        evening.lights << SceneStore::Light{ serialToString(rig.bulbs[2]->serial()), QStringLiteral("Bulb 3"), {}, true,
                                             { 0, 0, 30000, 2700 } };
        scenes.setLumenScenes({ evening });
        QCOMPARE(scenes.count(), 1);
        QVERIFY(!scenes.canSave());   // no hub: nothing to capture with
        QVERIFY(scenes.capture(QStringLiteral("Nope"), {}, 0).isEmpty());

        for (Device *d : rig.manager.devices())
            rig.manager.setPower(d->serialString(), d->serialString() == serialToString(rig.bulbs[1]->serial()));
        rig.manager.setColor(serialToString(rig.bulbs[0]->serial()), 0, 1, 1, 3500);
        QTRY_VERIFY(!rig.bulbs[0]->state().powered && rig.bulbs[1]->state().powered);

        QSignalSpy applied(&scenes, &SceneStore::applied);
        scenes.apply(QStringLiteral("evening"));
        QCOMPARE(scenes.applying(), QStringLiteral("evening"));
        QCOMPARE(scenes.applyTotal(), 3);
        QTRY_COMPARE(applied.size(), 1);
        QCOMPARE(applied.first().at(1).toInt(), 3);
        QCOMPARE(applied.first().at(2).toInt(), 0);
        QVERIFY(scenes.applying().isEmpty());
        QVERIFY(rig.bulbs[0]->state().powered);
        QCOMPARE(rig.bulbs[0]->state().color.hue, quint16(21845));
        QCOMPARE(rig.bulbs[0]->state().color.brightness, quint16(40000));
        QVERIFY(!rig.bulbs[1]->state().powered);
        QVERIFY(rig.bulbs[2]->state().powered);

        // An unreachable light is reported, not waited on forever.
        rig.manager.config()->setValue(Config::ReliableDeadlineMs, 1000);
        rig.manager.config()->setValue(Config::OfflineAfterMisses, 1);
        rig.manager.setPollInterval(200);
        rig.bulbs[2]->setOffline(true);
        QTRY_VERIFY_WITH_TIMEOUT(!rig.manager.find(serialToString(rig.bulbs[2]->serial()))->online(), 5000);
        applied.clear();
        scenes.apply(QStringLiteral("evening"));
        QTRY_COMPARE_WITH_TIMEOUT(applied.size(), 1, 10000);
        QCOMPARE(applied.first().at(2).toInt(), 1);
        QCOMPARE(scenes.applyFailed(), QStringList{ QStringLiteral("Bulb 3") });
    }

    // The hub's records and Lumen's scenes, both ways: serials, colours and the fields set.
    void sceneRecordsRoundTrip()
    {
        SceneStore::Scene s{ QStringLiteral("id-1"), QStringLiteral("Warm"), 1500, {},
                             QDateTime::fromMSecsSinceEpoch(1000), QDateTime::fromMSecsSinceEpoch(2000) };
        s.lights << SceneStore::Light{ QStringLiteral("d0:73:d5:00:00:2a"), QStringLiteral("Lamp"), QStringLiteral("Den"), true,
                                       { 21845, 65535, 32768, 2700 }, quint8(SceneStore::Power | SceneStore::Brightness) };
        const hub::SceneRecord r = SceneStore::toRecord(s);
        QCOMPARE(QString::fromStdString(r.lights.at(0).deviceId), QStringLiteral("lifx-d073d500002a"));
        QCOMPARE(qRound(r.lights.at(0).hue), 120);
        QCOMPARE(r.lights.at(0).fields, quint8(SceneStore::Power | SceneStore::Brightness));
        const SceneStore::Scene back = SceneStore::fromRecord(r);
        QCOMPARE(back.lights.at(0).serial, s.lights.at(0).serial);
        QCOMPARE(back.lights.at(0).color, s.lights.at(0).color);
        QCOMPARE(back.lights.at(0).fields, s.lights.at(0).fields);
        QCOMPARE(back.fadeMs, 1500);
        QCOMPARE(back.created, s.created);
    }

    void readsLifxCloudResponses()
    {
        bool ok = false;
        const auto lights = LifxCloud::parseLights(R"([
            {"id":"d073d5000001","label":"Bulb 1","connected":true,"group":{"id":"g1","name":"Kitchen"},"location":{"id":"l1"}},
            {"id":"d073d5000002","label":"Bulb 2","connected":false,"group":{"id":"g2"}}])", &ok);
        QVERIFY(ok);
        QCOMPARE(lights.size(), 2);
        QCOMPARE(lights[0].serial, QStringLiteral("d0:73:d5:00:00:01"));
        QVERIFY(!lights[1].connected);

        const auto scenes = LifxCloud::parseScenes(R"([{"uuid":"u-1","name":"Relax","updated_at":1700000000,"states":[
            {"selector":"id:d073d5000001","power":"on","brightness":0.5,"color":{"hue":120,"saturation":1,"kelvin":3500}},
            {"selector":"group_id:g2","brightness":0.25},
            {"selector":"all","power":"off"}]}])", &ok);
        QVERIFY(ok);
        QCOMPARE(scenes.size(), 1);
        QCOMPARE(scenes[0].states.size(), 3);
        const auto &first = scenes[0].states[0];
        QCOMPARE(first.fields, quint8(LifxCloud::State::Power | LifxCloud::State::Brightness | LifxCloud::State::Hue
                                      | LifxCloud::State::Saturation | LifxCloud::State::Kelvin));
        QCOMPARE(scenes[0].states[1].fields, quint8(LifxCloud::State::Brightness));
        QCOMPARE(scenes[0].states[2].fields, quint8(LifxCloud::State::Power));
        QVERIFY(!scenes[0].states[2].powered);

        LifxCloud::parseScenes("{\"error\":\"unauthorized\"}", &ok);
        QVERIFY(!ok);
    }

    void cloudScenesMatchLightsAndApplyPartially()
    {
        Rig rig(3);   // Bulb 1, 3 Kitchen (group 0101…); Bulb 2 Office (0202…)
        for (auto &b : rig.bulbs)
            b->state().color = { 0, 0, 65535, 2700 };
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.devices().size(), 3);
        // Apply builds on what each light reports, so wait for its full state (the label comes with it).
        QTRY_VERIFY([&] {
            const QList<Device *> all = rig.manager.devices();
            return std::all_of(all.begin(), all.end(), [](Device *d) { return !d->roomKey().isEmpty() && !d->label().isEmpty(); });
        }());
        SceneStore scenes(&rig.manager, nullptr, {});
        scenes.setLumenScenes({ { QStringLiteral("mine"), QStringLiteral("Mine"), 0, {}, {}, {} } });

        const QString kitchen = QString(32, QLatin1Char('0')).replace(QStringLiteral("00"), QStringLiteral("01"));
        SceneStore::ImportedState dimKitchen{ QStringLiteral("group_id:") + kitchen, SceneStore::Brightness, false, 0, 0, 0.25, 3500 };
        SceneStore::ImportedState redBulb2{ QStringLiteral("id:d073d5000002"),
                                            SceneStore::Power | SceneStore::Hue | SceneStore::Saturation, true, 0, 1, 0, 3500 };
        scenes.setCloudScenes({ { QStringLiteral("u-1"), QStringLiteral("Cloudy"), QDateTime::currentDateTime(), { dimKitchen, redBulb2 } } });

        // The cloud scene comes first, matched to three lights, and Lumen's own scene stays.
        QCOMPARE(scenes.count(), 2);
        const SceneStore::Scene *cloudy = scenes.scene(QStringLiteral("cloud:u-1"));
        QVERIFY(cloudy);
        QCOMPARE(cloudy->lights.size(), 3);
        QVERIFY(scenes.scene(scenes.index(1).data(SceneStore::IdRole).toString())->cloudId.isEmpty());

        // Read-only here, apart from the fade, which survives a re-sync.
        scenes.rename(cloudy->id, QStringLiteral("Mine now"));
        scenes.remove(cloudy->id);
        scenes.setFade(cloudy->id, 1500);
        QCOMPARE(scenes.scene(QStringLiteral("cloud:u-1"))->name, QStringLiteral("Cloudy"));
        scenes.setCloudScenes({ { QStringLiteral("u-1"), QStringLiteral("Cloudy"), QDateTime::currentDateTime(), { dimKitchen, redBulb2 } } });
        QCOMPARE(scenes.scene(QStringLiteral("cloud:u-1"))->fadeMs, 1500);
        scenes.setFade(QStringLiteral("cloud:u-1"), 0);

        // Applying sets only what the scene names: the Kitchen keeps its white, just dimmer;
        // Bulb 2 turns red but keeps its brightness.
        QSignalSpy applied(&scenes, &SceneStore::applied);
        scenes.apply(QStringLiteral("cloud:u-1"));
        QTRY_COMPARE(applied.size(), 1);
        QCOMPARE(applied.first().at(2).toInt(), 0);
        QCOMPARE(rig.bulbs[0]->state().color.brightness, quint16(16384));
        QCOMPARE(rig.bulbs[0]->state().color.kelvin, quint16(2700));
        QCOMPARE(rig.bulbs[0]->state().color.saturation, quint16(0));
        QCOMPARE(rig.bulbs[1]->state().color.saturation, quint16(65535));
        QCOMPARE(rig.bulbs[1]->state().color.brightness, quint16(65535));

        // A sync without it removes it; Lumen's own scene is untouched.
        scenes.setCloudScenes({});
        QCOMPARE(scenes.count(), 1);
    }

    void groupControlsAndCopyingALight()
    {
        Rig rig(3);
        rig.bulbs[0]->state().color = { 43690, 65535, 30000, 3500 };   // blue, dim
        rig.bulbs[2]->state().powered = false;
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.devices().size(), 3);
        QTRY_VERIFY([&] {
            const QList<Device *> all = rig.manager.devices();
            return std::all_of(all.begin(), all.end(), [](Device *d) { return !d->label().isEmpty(); });
        }());
        const QString s1 = serialToString(rig.bulbs[0]->serial()), s2 = serialToString(rig.bulbs[1]->serial()),
                      s3 = serialToString(rig.bulbs[2]->serial());

        // Copy Bulb 1 onto Bulbs 2 and 3: same colour, brightness and power; Bulb 3 turns on.
        rig.manager.copyLight(s1, { s2, s3, s1 });
        QTRY_COMPARE(rig.bulbs[1]->state().color.hue, quint16(43690));
        QTRY_VERIFY(rig.bulbs[2]->state().powered);
        QTRY_COMPARE(rig.bulbs[2]->state().color.brightness, quint16(30000));
        QCOMPARE(rig.bulbs[2]->state().color.saturation, quint16(65535));

        // One change, several lights.
        rig.manager.setBrightnessFor({ s1, s2, s3 }, 1.0);
        QTRY_VERIFY(std::all_of(rig.bulbs.begin(), rig.bulbs.end(),
                                [](const auto &b) { return b->state().color.brightness == 65535; }));
        rig.manager.setWhiteFor({ s1, s3 }, 2700);
        QTRY_COMPARE(rig.bulbs[2]->state().color.kelvin, quint16(2700));
        QCOMPARE(rig.bulbs[2]->state().color.saturation, quint16(0));
        QCOMPARE(rig.bulbs[1]->state().color.saturation, quint16(65535));   // not in the list
        rig.manager.setPowerFor({ s1, s2, s3 }, false);
        QTRY_VERIFY(std::none_of(rig.bulbs.begin(), rig.bulbs.end(), [](const auto &b) { return b->state().powered; }));
        QCOMPARE(rig.manager.allDevices().size(), 3);
    }

    void copyingALookGoesOneLightAtATime()
    {
        Rig rig(4);
        rig.manager.config()->setValue(Config::ReliableDeadlineMs, 1000);
        rig.bulbs[0]->state().color = { 43690, 65535, 30000, 3500 };   // blue, dim
        rig.bulbs[1]->state().color = { 0, 65535, 65535, 3500 };       // red, bright, but off
        rig.bulbs[1]->state().powered = false;
        rig.bulbs[2]->state().powered = false;
        rig.bulbs[3]->setIgnoreSets(true);
        rig.discovery.start();
        QTRY_VERIFY([&] {
            const QList<Device *> all = rig.manager.devices();
            return all.size() == 4 && std::all_of(all.begin(), all.end(), [](Device *d) { return !d->label().isEmpty(); });
        }());
        QStringList serials;
        for (const auto &b : rig.bulbs)
            serials << serialToString(b->serial());

        // At most one target has a request in flight at any moment.
        LookCopier copier(&rig.manager);
        int mostInFlight = 0;
        connect(&rig.manager, &DeviceManager::requestSettled, &copier, [&] {
            int n = 0;
            for (const QString &s : serials.mid(2))
                n += rig.manager.find(s)->powerPending() || rig.manager.find(s)->colorPending();
            mostInFlight = std::max(mostInFlight, n);
        });
        QSignalSpy finished(&copier, &LookCopier::finished);

        // The source is a "room" of bulbs 0 and 1: the look comes from bulb 0, the one that's on.
        copier.start({ serials[0], serials[1] }, { serials[2], serials[3], serials[0] }, QStringLiteral("Kitchen"),
                     QStringLiteral("Hall"));
        QVERIFY(copier.active());
        QCOMPARE(copier.total(), 2);   // the source's own lights are left out
        QCOMPARE(copier.current(), rig.manager.find(serials[2])->label());
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
        QVERIFY(!copier.active());
        QCOMPARE(copier.done(), 1);
        QCOMPARE(copier.failed(), QStringList{ rig.manager.find(serials[3])->label() });
        QCOMPARE(finished.first().at(2).toBool(), false);
        QVERIFY(mostInFlight <= 1);
        QVERIFY(rig.bulbs[2]->state().powered);
        QCOMPARE(rig.bulbs[2]->state().color.hue, quint16(43690));
        QCOMPARE(rig.bulbs[2]->state().color.brightness, quint16(30000));
        QVERIFY(!rig.bulbs[1]->state().powered);   // a source light: untouched

        // Stopping leaves the lights not yet reached as they were.
        rig.bulbs[3]->setIgnoreSets(false);
        rig.manager.setPower(serials[0], false);
        QTRY_VERIFY(!rig.bulbs[0]->state().powered);
        copier.start({ serials[0] }, { serials[2], serials[3] }, QStringLiteral("Bulb"), QStringLiteral("Hall"));
        copier.stop();
        QTRY_COMPARE(finished.size(), 2);
        QCOMPARE(finished.last().at(2).toBool(), true);
        QCOMPARE(copier.done(), 1);
        QVERIFY(!rig.bulbs[2]->state().powered);
        QVERIFY(rig.bulbs[3]->state().powered);
    }

    void remembersLightsWithoutPower()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("devices.json"));
        Rig rig(2);
        {
            KnownDevices known(&rig.manager, file);
            rig.discovery.start();
            QTRY_COMPARE(rig.manager.count(), 2);
            QTRY_VERIFY([&] {
                const QList<Device *> all = rig.manager.devices();
                return std::all_of(all.begin(), all.end(), [](Device *d) {
                    return d->product().known && !d->label().isEmpty() && !d->roomKey().isEmpty() && !d->firmware().isEmpty();
                });
            }());
            const QString serial = serialToString(rig.bulbs[1]->serial());
            rig.manager.setColor(serial, 120, 1, 0.5, 3500);
            QTRY_VERIFY(!rig.manager.find(serial)->colorPending());
            QCOMPARE(rig.manager.find(serial)->hsbk().hue, quint16(21845));
        }   // saved on the way out

        // The next run, with bulb 2 switched off at the wall: both show, as they were, in their rooms.
        rig.bulbs[1]->setOffline(true);
        LanClient client;
        QVERIFY(client.bind());
        Discovery discovery(&client);
        discovery.setBroadcastEnabled(false);
        DeviceManager manager(&client, &discovery);
        manager.setLanDirect(true);
        manager.setPollInterval(200);
        RoomListModel rooms(&manager);
        KnownDevices known(&manager, file);
        Audit audit(&manager);
        QCOMPARE(manager.count(), 2);
        QCOMPARE(known.count(), 2);
        QCOMPARE(rooms.count(), 2);
        QCOMPARE(rooms.rememberedCount(), 2);
        Device *one = manager.find(serialToString(rig.bulbs[0]->serial()));
        Device *two = manager.find(serialToString(rig.bulbs[1]->serial()));
        QVERIFY(one && two);
        QVERIFY(!two->online() && two->remembered());
        QCOMPARE(two->label(), QStringLiteral("Bulb 2"));
        QCOMPARE(two->group(), QStringLiteral("Office"));
        QVERIFY(two->supportsColor());
        QCOMPARE(two->firmware(), QStringLiteral("3.90"));
        QCOMPARE(two->hsbk().hue, quint16(21845));
        QVERIFY(two->lastSeen().isValid());

        // Bulb 1 has power: polled at its last address, it answers and is no longer just remembered.
        QTRY_VERIFY(one->online() && !one->remembered());
        QCOMPARE(rooms.rememberedCount(), 1);
        QCOMPARE(rooms.notRespondingCount(), 0);

        // Bulb 2 is a tidy-up, not a fault, and its unanswered polls don't count against it.
        audit.update();
        const QList<Audit::Finding> findings = audit.check(two);
        QCOMPARE(findings.size(), 1);
        QCOMPARE(findings.first().kind, QStringLiteral("notSeen"));
        QCOMPARE(audit.critical(), 0);
        QCOMPARE(audit.remembered(), 1);
        QTest::qWait(1000);
        QCOMPARE(two->pollsMissed(), 0);

        // Power back: it answers, and is a light like any other.
        rig.bulbs[1]->setOffline(false);
        QTRY_VERIFY(two->online() && !two->remembered());

        // Forgetting a light drops it from the file too.
        manager.forget(one->serialString());
        QCOMPARE(known.count(), 1);
        LanClient client3;
        Discovery discovery3(&client3);
        DeviceManager manager3(&client3, &discovery3);
        manager3.setLanDirect(true);
        KnownDevices known3(&manager3, file);
        QCOMPARE(manager3.count(), 1);
        QVERIFY(manager3.find(serialToString(rig.bulbs[1]->serial())));
    }

    void auditFindsProblemsWorstFirst()
    {
        Rig rig(4);
        rig.bulbs[0]->state().signalMilliwatts = 4e-9f;     // about -84 dBm: very weak
        rig.bulbs[1]->state().signalMilliwatts = 3.2e-8f;   // about -75 dBm: weak
        rig.bulbs[2]->state().label = QStringLiteral("LIFX Bulb 40DA6B");
        rig.bulbs[2]->state().group = {};
        rig.bulbs[3]->state().firmwareMinor = 70;           // the others run 3.90
        rig.discovery.start();
        QStringList serials;
        for (const auto &b : rig.bulbs)
            serials << serialToString(b->serial());
        QTRY_VERIFY([&] {
            const QList<Device *> all = rig.manager.devices();
            return all.size() == 4 && std::all_of(all.begin(), all.end(), [](Device *d) {
                return !d->label().isEmpty() && !d->roomKey().isEmpty() && d->rssi() != 0 && !d->firmware().isEmpty();
            });
        }());

        Audit audit(&rig.manager);
        audit.setCloudStatus([&](const QString &s) { return s == serials[1] ? QStringLiteral("missing") : QStringLiteral("linked"); });
        audit.setHasSetupCode([&](const QString &s) { return s == serials[0]; });
        audit.update();

        auto kinds = [&](int i) {
            QStringList out;
            for (const Audit::Finding &f : audit.check(rig.manager.find(serials[i])))
                out << f.kind;
            return out;
        };
        QCOMPARE(kinds(0), QStringList{ QStringLiteral("veryWeakSignal") });
        QCOMPARE(kinds(1), (QStringList{ QStringLiteral("weakSignal"), QStringLiteral("cloudMissing"), QStringLiteral("noSetupCode") }));
        QCOMPARE(kinds(2), (QStringList{ QStringLiteral("defaultName"), QStringLiteral("noRoom"), QStringLiteral("noSetupCode") }));
        QCOMPARE(kinds(3), (QStringList{ QStringLiteral("firmware"), QStringLiteral("noSetupCode") }));
        QCOMPARE(audit.critical(), 1);
        QCOMPARE(audit.warnings(), 2);
        QCOMPARE(audit.healthy(), 1);   // setup gaps alone don't make a light unhealthy
        QVERIFY(audit.cloudChecked());

        // Issues: critical first, then warnings, then the rest; each lists its lights.
        const QVariantList issues = audit.issues();
        QCOMPARE(issues.first().toMap().value("kind").toString(), QStringLiteral("veryWeakSignal"));
        QCOMPARE(issues.first().toMap().value("severity").toString(), QStringLiteral("critical"));
        const QVariantMap codes = issues.last().toMap();
        QCOMPARE(codes.value("kind").toString(), QStringLiteral("noSetupCode"));
        QCOMPARE(codes.value("lights").toList().size(), 3);
        QCOMPARE(codes.value("title").toString(), QStringLiteral("3 lights without a saved setup code"));
        // Lights: worst first.
        QCOMPARE(audit.lights().first().toMap().value("serial").toString(), serials[0]);
        QCOMPARE(audit.lights().last().toMap().value("severity").toString(), QString());

        // A light that stops answering is critical, and nothing else is judged from stale readings.
        rig.manager.config()->setValue(Config::OfflineAfterMisses, 1);
        rig.manager.setPollInterval(200);
        rig.bulbs[1]->setOffline(true);
        QTRY_VERIFY_WITH_TIMEOUT(!rig.manager.find(serials[1])->online(), 5000);
        QCOMPARE(kinds(1), (QStringList{ QStringLiteral("offline"), QStringLiteral("noSetupCode") }));

        // Thresholds come from Settings.
        rig.manager.config()->setValue(Config::AuditVeryWeakSignalDbm, -90);
        QCOMPARE(kinds(0), QStringList{ QStringLiteral("weakSignal") });
    }

    void regroupingMovesDeviceToAnotherRoom()
    {
        Rig rig(2);
        RoomListModel rooms(&rig.manager);
        rig.discovery.start();
        QTRY_COMPARE(rooms.count(), 2);

        // Bulb 2 joins the Kitchen; the Office empties and goes away.
        rig.bulbs[1]->state().group = rig.bulbs[0]->state().group;
        rig.manager.refresh(serialToString(rig.bulbs[1]->serial()));
        QTRY_COMPARE(rooms.count(), 1);
        QCOMPARE(rooms.room(0)->name(), QStringLiteral("Kitchen"));
        QCOMPARE(rooms.room(0)->count(), 2);
    }

    void workbenchActions()
    {
        Rig rig(2);
        rig.bulbs[1]->state().firmwareMinor = 70;   // same product, older firmware
        RoomListModel rooms(&rig.manager);
        rig.discovery.start();
        QTRY_COMPARE(rooms.count(), 2);
        Device *bulb2 = rig.manager.find(serialToString(rig.bulbs[1]->serial()));
        QVERIFY(bulb2);

        // Inspector details.
        QTRY_VERIFY(bulb2->uptimeMs() > 3 * 86'400'000LL);
        QVERIFY(bulb2->firmwareBuild().isValid());
        QTRY_VERIFY(bulb2->firmwareBehind());
        QCOMPARE(bulb2->newestFirmware(), QStringLiteral("3.90"));
        QVERIFY(!rig.manager.find(serialToString(rig.bulbs[0]->serial()))->firmwareBehind());

        rig.manager.identify(bulb2->serialString());
        QTRY_COMPARE(rig.bulbs[1]->state().waveforms, 1);
        rig.manager.reboot(bulb2->serialString());
        QTRY_COMPARE(rig.bulbs[1]->state().reboots, 1);

        // Move Bulb 2 into the Kitchen: Reliable, confirmed by StateGroup.
        Room *kitchen = rooms.find(rig.manager.find(serialToString(rig.bulbs[0]->serial()))->groupId());
        rig.manager.setGroup(bulb2->serialString(), kitchen->groupId(), kitchen->name());
        QVERIFY(bulb2->groupPending());
        QTRY_VERIFY(!bulb2->groupPending());
        QCOMPARE(rig.bulbs[1]->state().group.label, QStringLiteral("Kitchen"));
        QTRY_COMPARE(rooms.count(), 1);
        QVERIFY(bulb2->lastFailure().isEmpty());

        // A room that didn't exist: a fresh id and a name, stored in the light.
        const QString studio = DeviceManager::newGroupId();
        QCOMPARE(studio.size(), 32);
        QVERIFY(studio != DeviceManager::newGroupId());
        rig.manager.setGroup(bulb2->serialString(), studio, QStringLiteral("Studio"));
        QTRY_COMPARE(rooms.count(), 2);
        QCOMPARE(rig.bulbs[1]->state().group.label, QStringLiteral("Studio"));
        const QVariantList choices = rooms.choices();
        QCOMPARE(choices.size(), 2);
        QCOMPARE(choices.last().toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Studio"));
        QCOMPARE(choices.last().toMap().value(QStringLiteral("groupId")).toString(), studio);
    }

    void packetLogTimesRetriesAndFailures()
    {
        Rig rig(2);
        PacketLog log(&rig.client, rig.manager.config());
        sim::FakeBulb &bulb = *rig.bulbs.first();
        const QString serial = serialToString(bulb.serial());
        const auto kinds = [&](PacketLog::Kind k) {
            return std::count_if(log.entries().begin(), log.entries().end(), [&](const auto &e) { return e.kind == k; });
        };

        // A reply carries its round-trip time.
        rig.client.send(lightGet(bulb));
        QTRY_COMPARE(kinds(PacketLog::Kind::Received), 1);
        const auto &reply = log.entries().last();
        QCOMPARE(reply.serial, serial);
        QVERIFY(reply.rttMs >= 0);
        QVERIFY(PacketLog::format(reply).contains(QStringLiteral("LightState (107)")));

        // Lost packets show as retries; giving up shows as a failure.
        bulb.dropNext(1);
        auto r = lightGet(bulb);
        r.timeoutMs = 50;
        rig.client.send(r);
        QTRY_COMPARE(kinds(PacketLog::Kind::Received), 2);
        QCOMPARE(kinds(PacketLog::Kind::Retry), 1);

        bulb.setOffline(true);
        r.retries = 1;
        rig.client.send(r);
        QTRY_COMPARE(kinds(PacketLog::Kind::Failed), 1);

        // Narrow to the other bulb: none of this traffic is visible.
        log.setSerialFilter(serialToString(rig.bulbs[1]->serial()));
        QCOMPARE(log.count(), 0);
        rig.client.send(lightGet(*rig.bulbs[1]));
        QTRY_COMPARE(log.count(), 2);   // sent + received
        log.setSerialFilter({});
        QVERIFY(log.count() > 2);

        // The configured limit caps the log.
        rig.manager.config()->setValue(Config::PacketLogLimit, 100);
        for (int i = 0; i < 60; ++i)
            rig.client.send(lightGet(*rig.bulbs[1]));
        QTRY_VERIFY(log.entries().size() == 100);
    }

    void pacesMessagesToOneDevice()
    {
        Rig rig(1);
        rig.client.setMinInterval(50);
        for (int i = 0; i < 10; ++i)
            rig.client.send(lightGet(*rig.bulbs.first()));

        QTRY_COMPARE(rig.bulbs.first()->arrivals().size(), 10);
        const auto &t = rig.bulbs.first()->arrivals();
        QVERIFY2(t.last() - t.first() >= 9 * 50 - 20,
                 qPrintable(QStringLiteral("10 messages arrived within %1 ms").arg(t.last() - t.first())));
    }

    void retriesThroughPacketLoss()
    {
        Rig rig(1);
        rig.bulbs.first()->dropNext(2);
        bool replied = false;
        auto r = lightGet(*rig.bulbs.first());
        r.timeoutMs = 50;
        r.retries = 3;
        r.onReply = [&](const Packet &p) { replied = p.header.type == +MessageType::LightState; };
        rig.client.send(r);
        QTRY_VERIFY(replied);
        QCOMPARE(rig.bulbs.first()->arrivals().size(), 3);
        QCOMPARE(rig.client.pendingCount(), 0);
    }

    void failsAfterRetriesRunOut()
    {
        Rig rig(1);
        rig.bulbs.first()->setOffline(true);
        bool failed = false;
        auto r = lightGet(*rig.bulbs.first());
        r.timeoutMs = 30;
        r.retries = 2;
        r.onReply = [](const Packet &) { QFAIL("offline bulb replied"); };
        r.onFailure = [&] { failed = true; };
        rig.client.send(r);
        QTRY_VERIFY(failed);
        QCOMPARE(rig.bulbs.first()->arrivals().size(), 3);
    }

    void tracksOfflineAndRecovery()
    {
        Rig rig(1);
        rig.manager.setPollInterval(100);
        rig.discovery.start();
        QTRY_COMPARE(rig.manager.count(), 1);
        Device *d = rig.manager.devices().first();
        QTRY_VERIFY(!d->label().isEmpty());

        rig.bulbs.first()->setOffline(true);
        QTRY_VERIFY_WITH_TIMEOUT(!d->online(), 8000);

        rig.bulbs.first()->setOffline(false);
        QTRY_VERIFY_WITH_TIMEOUT(d->online(), 8000);
    }

    void sweepRanges()
    {
        QCOMPARE(Discovery::hostsIn(QStringLiteral("192.168.1.0/24"), 1024).size(), 254);
        QCOMPARE(Discovery::hostsIn(QStringLiteral("192.168.1.77/24"), 1024).first(), QHostAddress("192.168.1.1"));
        QCOMPARE(Discovery::hostsIn(QStringLiteral("192.168.1.0/24"), 1024).last(), QHostAddress("192.168.1.254"));
        QCOMPARE(Discovery::hostsIn(QStringLiteral("10.0.0.5"), 1024), QList<QHostAddress>{ QHostAddress("10.0.0.5") });
        QCOMPARE(Discovery::hostsIn(QStringLiteral("10.0.0.4/31"), 1024).size(), 2);
        QVERIFY(Discovery::hostsIn(QStringLiteral("10.0.0.0/16"), 1024).isEmpty());   // too many
        QVERIFY(Discovery::hostsIn(QStringLiteral("not a range"), 1024).isEmpty());
        QVERIFY(Discovery::hostsIn(QStringLiteral("fe80::1/64"), 1024).isEmpty());     // IPv4 only
    }

    void sweepFindsWhatBroadcastsMiss()
    {
        // A bulb on the standard port that discovery has no scan target for and can't broadcast to.
        LanClient client;
        QVERIFY(client.bind());
        Discovery discovery(&client);
        discovery.setBroadcastEnabled(false);
        DeviceManager manager(&client, &discovery);
        manager.setLanDirect(true);
        sim::FakeBulb bulb(Serial{ 0xd0, 0x73, 0xd5, 0, 0, 0x42 });
        if (!bulb.bind(QHostAddress::LocalHost, kDefaultPort))
            QSKIP("Port 56700 is in use on this machine");

        discovery.start();
        QTest::qWait(300);
        QCOMPARE(manager.count(), 0);

        QSignalSpy finished(&discovery, &Discovery::sweepChanged);
        QVERIFY(discovery.sweep(QStringLiteral("127.0.0.1/32")));
        QTRY_COMPARE(manager.count(), 1);
        QVERIFY(!discovery.sweeping());
        QCOMPARE(discovery.sweepTotal(), 1);

        QVERIFY(!discovery.sweep(QStringLiteral("10.0.0.0/8")));
        QVERIFY(discovery.sweepError().contains(QStringLiteral("10.0.0.0/8")));
    }

    void recognisesSetupNetworks()
    {
        const auto a = WifiScanner::parseSetupNetwork(QStringLiteral("LIFX Color A19 3A1F2B"));
        QVERIFY(a);
        QCOMPARE(a->product, QStringLiteral("LIFX Color A19"));
        QCOMPARE(a->macSuffix, QStringLiteral("3a1f2b"));
        const auto b = WifiScanner::parseSetupNetwork(QStringLiteral("LIFX_Mini_W_a0fd51"));
        QVERIFY(b);
        QCOMPARE(b->product, QStringLiteral("LIFX Mini W"));
        QCOMPARE(b->macSuffix, QStringLiteral("a0fd51"));
        QVERIFY(WifiScanner::parseSetupNetwork(QStringLiteral("LIFX 3A1F2B")));
        QVERIFY(!WifiScanner::parseSetupNetwork(QStringLiteral("Home WiFi")));
        QVERIFY(!WifiScanner::parseSetupNetwork(QStringLiteral("LIFX Guest")));   // no MAC suffix
        QVERIFY(!WifiScanner::parseSetupNetwork(QStringLiteral("MyLIFX 3A1F2B")));

        // The suffix may be the serial's or the Wi-Fi MAC's (serial + 1), wrapping at three bytes.
        QVERIFY(WifiScanner::matchesSerial(QStringLiteral("316fae"), QStringLiteral("d0:73:d5:31:6f:ae")));
        QVERIFY(WifiScanner::matchesSerial(QStringLiteral("316faf"), QStringLiteral("d0:73:d5:31:6f:ae")));
        QVERIFY(WifiScanner::matchesSerial(QStringLiteral("000000"), QStringLiteral("d0:73:d5:ff:ff:ff")));
        QVERIFY(!WifiScanner::matchesSerial(QStringLiteral("d46a99"), QStringLiteral("d0:73:d5:d4:6b:b9")));
    }

    void readsGatewayDeviceList()
    {
        // The shape of an AT&T BGW device list, with made-up devices.
        const QString page = QStringLiteral(R"(<html><body><table>
            <tr><th>MAC Address</th><td>d0:73:d5:31:6f:af</td></tr>
            <tr><th>IPv4 Address / Name</th><td>192.168.1.141 / LIFX-Mini-316FAE</td></tr>
            <tr><th>Status</th><td>on</td></tr>
            <tr><th>Connection Type</th><td>Wi-Fi 2.4 GHz<br>Type: Home<br>Name: HomeNet</td></tr>
            <tr><th>Name</th><td>ignored IPv6 row</td></tr>
            </table><table>
            <tr><th>MAC Address</th><td>d0:73:d5:65:0:d0</td></tr>
            <tr><th>IPv4 Address / Name</th><td>192.168.1.180 / LIFX-Color-6500CF</td></tr>
            <tr><th>Status</th><td>off</td></tr>
            <tr><th>Connection Type</th><td>Ethernet LAN-4</td></tr>
            </table><table>
            <tr><th>MAC Address</th><td>aa:bb:cc:dd:ee:ff</td></tr>
            <tr><th>IPv4 Address / Name</th><td>192.168.1.50 / laptop</td></tr>
            <tr><th>Connection Type</th><td>Wi-Fi 5 GHz Radio-2 Type: Home Name: HomeNet</td></tr>
            </table></body></html>)");

        const auto clients = AttGateway::parseDeviceList(page);
        QCOMPARE(clients.size(), 3);
        QCOMPARE(clients[0].ip, QStringLiteral("192.168.1.141"));
        QCOMPARE(clients[0].connection.network, QStringLiteral("HomeNet"));
        QCOMPARE(clients[0].connection.band, QStringLiteral("2.4 GHz"));
        QCOMPARE(clients[1].mac, QStringLiteral("d0:73:d5:65:00:d0"));   // zero-padded
        QCOMPARE(clients[1].connection.port, QStringLiteral("LAN-4"));
        QVERIFY(!clients[1].active);
        QCOMPARE(clients[2].connection.band, QStringLiteral("5 GHz"));

        AttGateway gateway(nullptr);
        gateway.load(page);
        QCOMPARE(gateway.ports(), QStringList{ QStringLiteral("LAN-4") });   // only ports with LIFX lights
        // By IP; and by MAC, where the Wi-Fi MAC is the serial + 1.
        QCOMPARE(gateway.describe(QStringLiteral("192.168.1.141"), {}), QStringLiteral("HomeNet · 2.4 GHz"));
        QCOMPARE(gateway.describe({}, QStringLiteral("d0:73:d5:31:6f:ae")), QStringLiteral("HomeNet · 2.4 GHz"));
        QCOMPARE(gateway.describe(QStringLiteral("192.168.1.180"), {}), QStringLiteral("Port LAN-4"));
        gateway.setPortName(QStringLiteral("LAN-4"), QStringLiteral("LivingRoom (Deco)"));
        QCOMPARE(gateway.describe(QStringLiteral("192.168.1.180"), {}), QStringLiteral("LivingRoom (Deco) · LAN-4"));
        QVERIFY(gateway.describe(QStringLiteral("192.168.1.99"), QStringLiteral("d0:73:d5:00:00:01")).isEmpty());
    }

    void setupCodes()
    {
        // Formats in, canonical codes out; typos and codes Apple never issues are refused.
        QCOMPARE(SetupCodes::parse(QStringLiteral("482-91-735"))->code, QStringLiteral("482-91-735"));
        QCOMPARE(SetupCodes::parse(QStringLiteral(" 48291735 "))->kind, QStringLiteral("HomeKit"));
        QVERIFY(!SetupCodes::parse(QStringLiteral("123-45-678")));
        QVERIFY(!SetupCodes::parse(QStringLiteral("111-11-111")));
        QVERIFY(!SetupCodes::parse(QStringLiteral("482-91-73")));
        QCOMPARE(SetupCodes::parse(QStringLiteral("3497-011-2332"))->kind, QStringLiteral("Matter"));
        QCOMPARE(SetupCodes::parse(QStringLiteral("34970112332"))->code, QStringLiteral("3497-011-2332"));
        // HomeKit QR payload: the code is the low 27 bits of the base-36 number.
        const QString payload = QStringLiteral("X-HM://") + QString::number((quint64(5) << 31) | 48291735, 36).toUpper().rightJustified(9, QLatin1Char('0')) + QStringLiteral("ABCD");
        QCOMPARE(SetupCodes::parse(payload)->code, QStringLiteral("482-91-735"));

        SetupCodes codes(std::make_unique<MemorySecretStore>(), false);
        QSignalSpy changed(&codes, &SetupCodes::changed);

        // Saved under the setup network's suffix before the light is on Wi-Fi…
        QVERIFY(codes.save(QStringLiteral("6747B9"), QStringLiteral("482 91 735"), QStringLiteral("Hall candle")));
        QVERIFY(codes.has(QStringLiteral("…6747b9")));
        // …found from the light's serial whether the suffix was the serial's or the Wi-Fi MAC's.
        QVERIFY(codes.has(QStringLiteral("d0:73:d5:67:47:b9")));
        QVERIFY(codes.has(QStringLiteral("d0:73:d5:67:47:b8")));
        QVERIFY(!codes.has(QStringLiteral("d0:73:d5:67:47:b6")));
        QCOMPARE(codes.reveal(QStringLiteral("d0:73:d5:67:47:b9")), QStringLiteral("482-91-735"));
        QCOMPARE(codes.note(QStringLiteral("6747b9")), QStringLiteral("Hall candle"));

        // Once it's on the network, it's filed under the serial.
        codes.adopt(QStringLiteral("d0:73:d5:67:47:b9"));
        QCOMPARE(codes.entries().first().toMap().value(QStringLiteral("key")).toString(), QStringLiteral("d073d56747b9"));
        QCOMPARE(codes.reveal(QStringLiteral("6747b9")), QStringLiteral("482-91-735"));

        QVERIFY(!codes.save(QStringLiteral("6747b9"), QStringLiteral("not a code")));
        QVERIFY(!codes.error().isEmpty());
        QVERIFY(codes.remove(QStringLiteral("d0:73:d5:67:47:b9")));
        QVERIFY(!codes.has(QStringLiteral("6747b9")));
        QVERIFY(changed.size() >= 4);
    }

    void parsesScanTargets()
    {
        QCOMPARE(Discovery::parseScanTarget(QStringLiteral("10.0.4.20")).size(), 1);
        QCOMPARE(Discovery::parseScanTarget(QStringLiteral("10.0.4.20")).first().port, kDefaultPort);
        QCOMPARE(Discovery::parseScanTarget(QStringLiteral("127.0.0.1:56701-56720")).size(), 20);
        QVERIFY(Discovery::parseScanTarget(QStringLiteral("not-an-ip")).isEmpty());
        QVERIFY(Discovery::parseScanTarget(QStringLiteral("127.0.0.1:9-3")).isEmpty());
    }

    void displayColors()
    {
        QCOMPARE(displayColor({ 0, 65535, 65535, 3500 }), QStringLiteral("#ff0000"));
        QCOMPARE(displayColor({ 21845, 65535, 65535, 3500 }), QStringLiteral("#00ff00"));
        // Unsaturated colours follow the white point: 2700K is amber, 9000K leans blue.
        const QString warm = displayColor({ 0, 0, 65535, 2700 }), cool = displayColor({ 0, 0, 65535, 9000 });
        QVERIFY2(warm.startsWith(QLatin1String("#ff")) && warm.mid(5, 2).toInt(nullptr, 16) < 0x80, qPrintable(warm));
        QVERIFY2(cool.endsWith(QLatin1String("ff")) && cool.mid(1, 2).toInt(nullptr, 16) < 0xf0, qPrintable(cool));
    }
};

QTEST_GUILESS_MAIN(TestLan)
#include "tst_lan.moc"
