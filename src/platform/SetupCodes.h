#pragma once

#include "SecretStore.h"

#include <QDateTime>
#include <QObject>
#include <QVariantList>

namespace lumen {

// The HomeKit and Matter setup codes of your lights, so a reset never means hunting for the box.
// Codes are secrets (they let anyone in range add the light to their home), so they live in the
// SecretStore (Keychain); only the index (which light, which kind, a note, when) is kept in
// QSettings. A light is identified by its serial when known, else by the 6 hex digits at the end
// of its MAC (from its setup network or label); lookups match either, and serial + 1.
class SetupCodes : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool supported READ supported CONSTANT)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(int revision READ revision NOTIFY changed)   // bumps on every change; bind to it in QML
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)

public:
    struct Parsed
    {
        QString kind;   // "HomeKit" or "Matter"
        QString code;   // HomeKit "123-45-678"; Matter digits as printed, grouped
    };

    struct Entry
    {
        QString key;     // 12 hex digits (serial) or 6 (MAC suffix), lower case
        QString kind;
        QString note;
        QDateTime saved;
    };

    // `store` is used for the codes; `persistent` keeps the index in QSettings.
    SetupCodes(std::unique_ptr<SecretStore> store, bool persistent, QObject *parent = nullptr);

    bool supported() const { return m_store->supported(); }
    QString error() const { return m_error; }
    int revision() const { return m_revision; }
    QVariantList entries() const;

    // `light` is a serial ("d0:73:d5:67:47:b9") or a MAC suffix ("6747B9").
    Q_INVOKABLE bool has(const QString &light) const { return find(light) >= 0; }
    Q_INVOKABLE QString kind(const QString &light) const;
    Q_INVOKABLE QString note(const QString &light) const;
    // Reads the code from the store; empty (with `error` set) if it can't.
    Q_INVOKABLE QString reveal(const QString &light);
    // Parses and checks `text`; on success stores it and returns true, else sets `error`.
    Q_INVOKABLE bool save(const QString &light, const QString &text, const QString &note = {});
    Q_INVOKABLE bool remove(const QString &light);
    // When a light shows up on the network, a code saved under its MAC suffix moves to its serial.
    void adopt(const QString &serial);

    // Accepts "123-45-678", "12345678", an "X-HM://" HomeKit QR payload, or an 11/21 digit Matter
    // manual code. nullopt for anything else, including codes Apple never issues.
    static std::optional<Parsed> parse(const QString &text);
    // 12 hex digits for a serial or full MAC, 6 for a suffix, empty if neither.
    static QString keyFor(const QString &light);

signals:
    void changed();

private:
    int find(const QString &light) const;
    void saveIndex();
    void fail(const QString &message);

    std::unique_ptr<SecretStore> m_store;
    bool m_persistent;
    QList<Entry> m_entries;
    QString m_error;
    int m_revision = 0;
};

} // namespace lumen
