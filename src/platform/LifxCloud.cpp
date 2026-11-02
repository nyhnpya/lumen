#include "LifxCloud.h"

#include "Config.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>

namespace lumen {

namespace {
const QString kApi = QStringLiteral("https://api.lifx.com/v1");
const QString kTokenAccount = QStringLiteral("token");
}

LifxCloud::LifxCloud(std::unique_ptr<SecretStore> store, const Config *config, QObject *parent)
    : QObject(parent)
    , m_store(std::move(store))
    , m_config(config)
    , m_network(new QNetworkAccessManager(this))
{
    QString error;
    if (const auto token = m_store->read(kTokenAccount, &error))
        m_token = QString::fromUtf8(*token);
    connect(&m_timer, &QTimer::timeout, this, &LifxCloud::refresh);
    if (m_config) {
        connect(m_config, &Config::changed, this, &LifxCloud::applyConfig);
        applyConfig();
    }
    if (hasToken())
        QTimer::singleShot(0, this, &LifxCloud::refresh);
}

void LifxCloud::applyConfig()
{
    const int interval = m_config->value(Config::CloudRefreshMs);
    if (interval > 0)
        m_timer.start(interval);
    else
        m_timer.stop();
}

QString LifxCloud::serialFromId(const QString &id)
{
    if (!QRegularExpression(QStringLiteral("^[0-9a-fA-F]{12}$")).match(id).hasMatch())
        return id;
    QStringList parts;
    for (int i = 0; i < 12; i += 2)
        parts << id.mid(i, 2).toLower();
    return parts.join(QLatin1Char(':'));
}

QList<LifxCloud::CloudLight> LifxCloud::parseLights(const QByteArray &json, bool *ok)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    *ok = doc.isArray();
    QList<CloudLight> out;
    for (const QJsonValue &v : doc.array()) {
        const QJsonObject o = v.toObject();
        out.append({ serialFromId(o.value(QStringLiteral("id")).toString()), o.value(QStringLiteral("label")).toString(),
                     o.value(QStringLiteral("connected")).toBool(),
                     o.value(QStringLiteral("group")).toObject().value(QStringLiteral("id")).toString(),
                     o.value(QStringLiteral("location")).toObject().value(QStringLiteral("id")).toString() });
    }
    return out;
}

QList<LifxCloud::CloudScene> LifxCloud::parseScenes(const QByteArray &json, bool *ok)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    *ok = doc.isArray();
    QList<CloudScene> out;
    for (const QJsonValue &v : doc.array()) {
        const QJsonObject o = v.toObject();
        CloudScene scene{ o.value(QStringLiteral("uuid")).toString(), o.value(QStringLiteral("name")).toString(),
                          QDateTime::fromSecsSinceEpoch(o.value(QStringLiteral("updated_at")).toInteger()), {} };
        for (const QJsonValue &sv : o.value(QStringLiteral("states")).toArray()) {
            const QJsonObject s = sv.toObject();
            State state;
            state.selector = s.value(QStringLiteral("selector")).toString();
            if (s.contains(QStringLiteral("power"))) {
                state.fields |= State::Power;
                state.powered = s.value(QStringLiteral("power")).toString() == QLatin1String("on");
            }
            if (s.contains(QStringLiteral("brightness"))) {
                state.fields |= State::Brightness;
                state.brightness = s.value(QStringLiteral("brightness")).toDouble();
            }
            const QJsonObject c = s.value(QStringLiteral("color")).toObject();
            if (c.contains(QStringLiteral("hue"))) {
                state.fields |= State::Hue;
                state.hue = c.value(QStringLiteral("hue")).toDouble();
            }
            if (c.contains(QStringLiteral("saturation"))) {
                state.fields |= State::Saturation;
                state.saturation = c.value(QStringLiteral("saturation")).toDouble();
            }
            if (c.contains(QStringLiteral("kelvin"))) {
                state.fields |= State::Kelvin;
                state.kelvin = c.value(QStringLiteral("kelvin")).toInt();
            }
            // Some scenes carry brightness inside the colour.
            if (!(state.fields & State::Brightness) && c.contains(QStringLiteral("brightness"))) {
                state.fields |= State::Brightness;
                state.brightness = c.value(QStringLiteral("brightness")).toDouble();
            }
            if (!state.selector.isEmpty())
                scene.states << state;
        }
        if (!scene.uuid.isEmpty())
            out << scene;
    }
    return out;
}

QNetworkReply *LifxCloud::get(const QString &path, const QString &token)
{
    QNetworkRequest request(QUrl(kApi + path));
    request.setRawHeader("Authorization", "Bearer " + token.toUtf8());
    request.setTransferTimeout(m_config ? m_config->value(Config::CloudTimeoutMs) : 15'000);
    return m_network->get(request);
}

void LifxCloud::setToken(const QString &token)
{
    const QString trimmed = token.trimmed();
    if (trimmed.isEmpty())
        return;
    fetch(trimmed, true);
}

void LifxCloud::signOut()
{
    QString error;
    m_store->remove(kTokenAccount, &error);
    m_token.clear();
    m_lights.clear();
    m_scenes.clear();
    m_lastSync = {};
    m_error.clear();
    ++m_revision;
    emit changed();
    emit scenesUpdated();
}

void LifxCloud::refresh()
{
    if (hasToken())
        fetch(m_token, false);
}

// Lights, then scenes. A new token is only kept once both have been read with it.
void LifxCloud::fetch(const QString &token, bool storeOnSuccess)
{
    if (m_busy)
        return;
    m_busy = true;
    emit changed();

    QNetworkReply *lights = get(QStringLiteral("/lights/all"), token);
    connect(lights, &QNetworkReply::finished, this, [this, lights, token, storeOnSuccess] {
        lights->deleteLater();
        const int status = lights->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 401) {
            fail(tr("LIFX Cloud didn't accept the token. Check it at cloud.lifx.com, or make a new one."));
            return;
        }
        if (lights->error() != QNetworkReply::NoError) {
            fail(tr("Couldn't reach LIFX Cloud: %1").arg(lights->errorString()));
            return;
        }
        bool ok = false;
        const QList<CloudLight> parsed = parseLights(lights->readAll(), &ok);
        if (!ok) {
            fail(tr("LIFX Cloud sent something unexpected for the lights."));
            return;
        }

        QNetworkReply *scenes = get(QStringLiteral("/scenes"), token);
        connect(scenes, &QNetworkReply::finished, this, [this, scenes, parsed, token, storeOnSuccess] {
            scenes->deleteLater();
            bool ok = false;
            const QList<CloudScene> sceneList = parseScenes(scenes->readAll(), &ok);
            if (scenes->error() != QNetworkReply::NoError || !ok) {
                fail(tr("Couldn't read scenes from LIFX Cloud: %1").arg(scenes->errorString()));
                return;
            }
            if (storeOnSuccess) {
                QString error;
                if (!m_store->write(kTokenAccount, token.toUtf8(), &error)) {
                    fail(tr("The token works, but couldn't be saved: %1").arg(error));
                    return;
                }
                m_token = token;
            }
            m_lights.clear();
            for (const CloudLight &l : parsed)
                m_lights.insert(l.serial, l);
            m_scenes = sceneList;
            m_lastSync = QDateTime::currentDateTime();
            m_error.clear();
            m_busy = false;
            ++m_revision;
            emit changed();
            emit scenesUpdated();
        });
    });
}

void LifxCloud::fail(const QString &message)
{
    m_busy = false;
    m_error = message;
    ++m_revision;
    emit changed();
}

QString LifxCloud::status(const QString &serial) const
{
    if (!hasToken() || m_lastSync.isNull())
        return {};
    const auto it = m_lights.constFind(serial.toLower());
    if (it == m_lights.constEnd())
        return QStringLiteral("missing");
    return it->connected ? QStringLiteral("linked") : QStringLiteral("offline");
}

} // namespace lumen
