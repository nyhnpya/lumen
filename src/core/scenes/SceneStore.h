#pragma once

#include "hub/HubBus.h"
#include "lifx/Messages.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QHash>

namespace lumen {

class Device;
class DeviceManager;

class HubLink;

// Scenes: a saved state (power and colour) for a set of lights, with a fade. Lumen's own scenes live
// on Lumen Hub, which captures them from its lights and publishes them over DDS; this keeps no copy,
// only what the hub last published. LIFX Cloud scenes are shown alongside, read-only, and held in
// memory. Either kind is applied from here with Reliable delivery, colour first and then power, so a
// light never flashes its old colour (through the hub, when Lumen is using it).
//
// Scenes from before the hub kept them, in a file on this computer, are handed to the hub once it's
// there; the file is set aside when the hub has them all.
class SceneStore : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    // Lumen Hub is there to keep scenes: capture and changes need it.
    Q_PROPERTY(bool canSave READ canSave NOTIFY canSaveChanged)
    Q_PROPERTY(QString applying READ applying NOTIFY progressChanged)   // id of the scene being applied
    Q_PROPERTY(int applyTotal READ applyTotal NOTIFY progressChanged)
    Q_PROPERTY(int applyDone READ applyDone NOTIFY progressChanged)    // lights that reported the scene
    Q_PROPERTY(QStringList applyFailed READ applyFailed NOTIFY progressChanged)   // labels that didn't

public:
    // Which parts of a light's state a scene sets. Captured scenes set everything; LIFX Cloud
    // scenes can set any subset, and the rest of the light is left as it is.
    enum Field : quint8 { Hue = 1, Saturation = 2, Brightness = 4, Kelvin = 8, Power = 16, AllFields = 31 };

    struct Light
    {
        QString serial;
        QString label;     // at capture, for display when the light is missing
        QString room;
        bool powered = false;
        lifx::Hsbk color;
        quint8 fields = AllFields;
    };

    struct Scene
    {
        QString id;
        QString name;
        int fadeMs = 500;
        QList<Light> lights;
        QDateTime created, modified;
        QString cloudId;   // LIFX Cloud scene uuid; such scenes are read-only here
    };

    // A scene as LIFX Cloud describes it, before its selectors are matched to lights.
    struct ImportedState
    {
        QString selector;  // "id:d073d5…", "group_id:…", "location_id:…", "label:…", "all"
        quint8 fields = 0;
        bool powered = false;
        double hue = 0, saturation = 0, brightness = 0;   // degrees, 0-1, 0-1
        int kelvin = 3500;
    };
    struct ImportedScene
    {
        QString uuid;
        QString name;
        QDateTime updated;
        QList<ImportedState> states;
    };

    enum Role { IdRole = Qt::UserRole + 1, NameRole, FadeRole, LightCountRole, OnCountRole, ColorsRole, RoomsRole, ModifiedRole,
                CloudRole };

    // `hub`: where Lumen's scenes live (null: none, tests). `oldFile`: scenes kept on this computer
    // before the hub kept them, to hand over (empty: none).
    SceneStore(DeviceManager *manager, HubLink *hub, const QString &oldFile, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_scenes.size(); }
    bool canSave() const;
    const Scene *scene(const QString &id) const;
    QString applying() const { return m_applying; }
    int applyTotal() const { return m_applyTotal; }
    int applyDone() const { return m_applyDone; }
    QStringList applyFailed() const { return m_applyFailed; }

    // Asks the hub to capture the online lights in these rooms (group ids; empty for every room).
    // Returns the new scene's id, which shows once the hub has it; empty without the hub.
    Q_INVOKABLE QString capture(const QString &name, const QStringList &groupIds, int fadeMs);
    // Asks the hub to capture the same lights again, as they are now.
    Q_INVOKABLE void update(const QString &id);
    Q_INVOKABLE void apply(const QString &id);
    Q_INVOKABLE void rename(const QString &id, const QString &name);
    Q_INVOKABLE void setFade(const QString &id, int fadeMs);
    Q_INVOKABLE void remove(const QString &id);

    // Editing a scene. Its lights as maps: { serial, label, room, online (the light is here now),
    // powered, hue (degrees), saturation, brightness (0-1), kelvin, fields (the Field bits it sets) }.
    Q_INVOKABLE QVariantList lights(const QString &id) const;
    // A light as it is now, in the same form, to add to a scene: it sets everything. Empty if unknown.
    Q_INVOKABLE QVariantMap lightNow(const QString &serial) const;
    // Shows these lights (in that form) as they'd be, on the lights themselves, with the fade; nothing
    // is saved. Lights that aren't here are skipped.
    Q_INVOKABLE void preview(const QVariantList &lights, int fadeMs);
    // Saves the scene whole, to the hub: its name, fade and lights. False for a LIFX Cloud scene, one
    // that isn't known, or without the hub.
    Q_INVOKABLE bool save(const QString &id, const QString &name, int fadeMs, const QVariantList &lights);

    // Replaces the LIFX Cloud scenes with these, matching their selectors to known lights. Lumen's
    // own scenes are untouched; a cloud scene keeps the fade chosen here.
    void setCloudScenes(const QList<ImportedScene> &scenes);

    // Replaces Lumen's own scenes with these: what the hub publishes (and tests).
    void setLumenScenes(const QList<Scene> &scenes);

    // Between the hub's records and Scene: serials as "d0:73:…" here, "lifx-d073…" there.
    static Scene fromRecord(const hub::SceneRecord &r);
    static hub::SceneRecord toRecord(const Scene &s);

signals:
    void countChanged();
    void canSaveChanged();
    void progressChanged();
    void applied(const QString &id, int done, int failed);

private:
    Light snapshot(const Device *d) const;
    int indexOf(const QString &id) const;
    void rebuild();
    void readHub();
    void handOver();
    void lightSettled(Device *device, bool confirmed);
    void finishLight(const QString &serial, bool ok);

    DeviceManager *m_manager;
    HubLink *m_hub;
    QString m_oldFile;
    QList<Scene> m_lumen;            // the hub's, oldest first
    QList<Scene> m_cloud;            // LIFX Cloud's
    QHash<QString, int> m_cloudFade; // fades chosen here for cloud scenes, for as long as Lumen runs
    QList<Scene> m_scenes;           // what the model shows: the cloud's, then Lumen's
    QStringList m_handingOver;       // ids sent to the hub from the old file, not yet back

    // The apply in progress: requests still to settle per light, and whether any failed.
    QString m_applying;
    QHash<QString, int> m_outstanding;
    QHash<QString, bool> m_lightFailed;
    int m_applyTotal = 0, m_applyDone = 0;
    QStringList m_applyFailed;
};

} // namespace lumen
