#pragma once

#include "SecretStore.h"

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QTimer>

#include <memory>

class QNetworkAccessManager;
class QNetworkReply;

namespace lumen {

class Config;

// The LIFX Cloud HTTP API (api.lifx.com/v1), with a personal access token kept in the
// SecretStore. Reads the account's lights (which lights the cloud knows, and whether they're
// connected) and scenes. The API can list and activate scenes but not create or edit them.
class LifxCloud : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hasToken READ hasToken NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QDateTime lastSync READ lastSync NOTIFY changed)
    Q_PROPERTY(int lightCount READ lightCount NOTIFY changed)
    Q_PROPERTY(int sceneCount READ sceneCount NOTIFY changed)
    Q_PROPERTY(int revision READ revision NOTIFY changed)   // bumps on every change; bind to it in QML

public:
    struct CloudLight
    {
        QString serial;      // "d0:73:d5:…"
        QString label;
        bool connected = false;
        QString groupId, locationId;
    };

    // One entry of a scene. Each field is optional in the API; `fields` says which are present.
    struct State
    {
        enum Field : quint8 { Hue = 1, Saturation = 2, Brightness = 4, Kelvin = 8, Power = 16 };
        QString selector;    // "id:d073d5…", "group_id:…", "location_id:…", "label:…", "all"
        quint8 fields = 0;
        bool powered = false;
        double hue = 0, saturation = 0, brightness = 0;   // degrees, 0-1, 0-1
        int kelvin = 3500;
    };

    struct CloudScene
    {
        QString uuid;
        QString name;
        QDateTime updated;
        QList<State> states;
    };

    LifxCloud(std::unique_ptr<SecretStore> store, const Config *config, QObject *parent = nullptr);

    bool hasToken() const { return !m_token.isEmpty(); }
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }
    QDateTime lastSync() const { return m_lastSync; }
    int lightCount() const { return m_lights.size(); }
    int sceneCount() const { return m_scenes.size(); }
    int revision() const { return m_revision; }
    const QList<CloudScene> &scenes() const { return m_scenes; }

    // Checks the token against the account; keeps it in the store only if it works.
    Q_INVOKABLE void setToken(const QString &token);
    Q_INVOKABLE void signOut();
    Q_INVOKABLE void refresh();
    // "linked", "offline" (in the account, but the cloud can't reach it), "missing" (not in the
    // account), or "" when not signed in or not read yet.
    Q_INVOKABLE QString status(const QString &serial) const;

    static QList<CloudLight> parseLights(const QByteArray &json, bool *ok);
    static QList<CloudScene> parseScenes(const QByteArray &json, bool *ok);
    // "d073d5abcdef" → "d0:73:d5:ab:cd:ef"; unchanged if it isn't 12 hex digits.
    static QString serialFromId(const QString &id);

signals:
    void changed();
    void scenesUpdated();

private:
    QNetworkReply *get(const QString &path, const QString &token);
    void fetch(const QString &token, bool storeOnSuccess);
    void fail(const QString &message);
    void applyConfig();

    std::unique_ptr<SecretStore> m_store;
    const Config *m_config;
    QNetworkAccessManager *m_network;
    QTimer m_timer;
    QString m_token;
    bool m_busy = false;
    QString m_error;
    QDateTime m_lastSync;
    QHash<QString, CloudLight> m_lights;   // by serial
    QList<CloudScene> m_scenes;
    int m_revision = 0;
};

} // namespace lumen
