#pragma once

#include "LanClient.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QElapsedTimer>

namespace lumen {
class Config;
}

namespace lumen::lifx {

// Every message the LanClient sends or receives, for the Workbench. Marks retries, times replies
// to our requests, and records requests that ran out of retries. Keeps the newest
// Config::PacketLogLimit entries; the view can be narrowed to one device and paused.
class PacketLog : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString serialFilter READ serialFilter WRITE setSerialFilter NOTIFY serialFilterChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum class Kind { Sent, Retry, Received, Other, Failed };
    Q_ENUM(Kind)

    struct Entry
    {
        QDateTime time;
        Kind kind = Kind::Sent;
        QString address;     // host:port of the device, or the broadcast address
        QString serial;      // "" for broadcasts
        quint16 type = 0;
        quint8 sequence = 0;
        int bytes = 0;
        int rttMs = -1;      // replies to our requests
        int attempt = 0;     // retries: 1, 2, …
    };

    enum Role { TimeRole = Qt::UserRole + 1, KindRole, TextRole, SerialRole };

    PacketLog(LanClient *client, const Config *config, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString serialFilter() const { return m_filter; }
    void setSerialFilter(const QString &serial);
    bool paused() const { return m_paused; }
    void setPaused(bool paused);
    int count() const { return m_visible.size(); }
    const QList<Entry> &entries() const { return m_all; }

    Q_INVOKABLE void clear();
    // The visible entries as text, one per line, for copying.
    Q_INVOKABLE QString text() const;

    // `withPeer`: include the device's address (left out when the log shows one device).
    static QString format(const Entry &e, bool withPeer = true);

signals:
    void serialFilterChanged();
    void pausedChanged();
    void countChanged();

private:
    void append(Entry e);
    bool visible(const Entry &e) const;
    void rebuild();
    static quint64 key(const Serial &s, quint8 sequence);

    const Config *m_config;
    quint32 m_source;
    QList<Entry> m_all;
    QList<Entry> m_visible;
    QString m_filter;
    bool m_paused = false;

    struct InFlight { qint64 sentAt = 0; int attempt = 0; quint16 type = 0; };
    QHash<quint64, InFlight> m_inFlight;   // by (target, sequence)
    QElapsedTimer m_clock;
};

} // namespace lumen::lifx
