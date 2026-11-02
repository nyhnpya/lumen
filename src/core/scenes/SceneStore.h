#pragma once

#include "lifx/Messages.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QHash>

namespace lumen {

class Device;
class DeviceManager;

// Lumen's own scenes: a saved state (power and colour) for a set of lights, with a fade.
// Captured from what the lights report and applied with Reliable delivery, colour first and then
// power, so a light never flashes its old colour. Kept as JSON in a file. Cloud sync comes later
// and builds on this.
class SceneStore : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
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

    // `file`: where scenes are kept; empty keeps them in memory only (tests).
    SceneStore(DeviceManager *manager, const QString &file, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_scenes.size(); }
    const Scene *scene(const QString &id) const;
    QString applying() const { return m_applying; }
    int applyTotal() const { return m_applyTotal; }
    int applyDone() const { return m_applyDone; }
    QStringList applyFailed() const { return m_applyFailed; }

    // Captures the online lights in these rooms (group ids; empty for every room). Returns the id.
    Q_INVOKABLE QString capture(const QString &name, const QStringList &groupIds, int fadeMs);
    // Re-captures the same lights as they are now.
    Q_INVOKABLE void update(const QString &id);
    Q_INVOKABLE void apply(const QString &id);
    Q_INVOKABLE void rename(const QString &id, const QString &name);
    Q_INVOKABLE void setFade(const QString &id, int fadeMs);
    Q_INVOKABLE void remove(const QString &id);

    // Replaces the LIFX Cloud scenes with these, matching their selectors to known lights. Lumen's
    // own scenes are untouched; a cloud scene keeps the fade chosen here.
    void setCloudScenes(const QList<ImportedScene> &scenes);

signals:
    void countChanged();
    void progressChanged();
    void applied(const QString &id, int done, int failed);

private:
    Light snapshot(const Device *d) const;
    int indexOf(const QString &id) const;
    void changedAt(int row);
    void load();
    void save() const;
    void lightSettled(Device *device, bool confirmed);
    void finishLight(const QString &serial, bool ok);

    DeviceManager *m_manager;
    QString m_file;
    QList<Scene> m_scenes;

    // The apply in progress: requests still to settle per light, and whether any failed.
    QString m_applying;
    QHash<QString, int> m_outstanding;
    QHash<QString, bool> m_lightFailed;
    int m_applyTotal = 0, m_applyDone = 0;
    QStringList m_applyFailed;
};

} // namespace lumen
