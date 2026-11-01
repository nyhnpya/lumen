#include "SetupCodes.h"

#include <QRegularExpression>
#include <QSettings>
#include <QVariantMap>

namespace lumen {

namespace {

const QString kIndexKey = QStringLiteral("setupCodes/index");

// Apple's HomeKit spec forbids these as setup codes, so one of them is a typo.
bool forbiddenHomeKitCode(const QString &digits)
{
    if (digits == QLatin1String("12345678") || digits == QLatin1String("87654321"))
        return true;
    return digits.count(digits.at(0)) == digits.size();   // 00000000 … 99999999
}

QString homeKitFormat(const QString &digits)
{
    return digits.left(3) + QLatin1Char('-') + digits.mid(3, 2) + QLatin1Char('-') + digits.mid(5);
}

// Last 24 bits of a key, for comparing a serial with a MAC suffix.
quint32 low24(const QString &key)
{
    return key.right(6).toUInt(nullptr, 16);
}

} // namespace

SetupCodes::SetupCodes(std::unique_ptr<SecretStore> store, bool persistent, QObject *parent)
    : QObject(parent)
    , m_store(std::move(store))
    , m_persistent(persistent)
{
    if (!persistent)
        return;
    for (const QVariant &v : QSettings().value(kIndexKey).toList()) {
        const QVariantMap m = v.toMap();
        m_entries.append({ m.value(QStringLiteral("key")).toString(), m.value(QStringLiteral("kind")).toString(),
                           m.value(QStringLiteral("note")).toString(), m.value(QStringLiteral("saved")).toDateTime() });
    }
}

QString SetupCodes::keyFor(const QString &light)
{
    QString hex = light.toLower();
    hex.remove(QRegularExpression(QStringLiteral("[^0-9a-f]")));
    return hex.size() == 12 || hex.size() == 6 ? hex : QString();
}

// Exact key first; otherwise the same last three bytes, or one apart (Wi-Fi MAC = serial + 1),
// as long as any full serials agree too.
int SetupCodes::find(const QString &light) const
{
    const QString key = keyFor(light);
    if (key.isEmpty())
        return -1;
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].key == key)
            return i;
    }
    for (int i = 0; i < m_entries.size(); ++i) {
        const QString &other = m_entries[i].key;
        if (key.size() == 12 && other.size() == 12 && key.left(6) != other.left(6))
            continue;
        const quint32 a = low24(key), b = low24(other);
        if (a == b || ((a + 1) & 0xFFFFFF) == b || ((b + 1) & 0xFFFFFF) == a)
            return i;
    }
    return -1;
}

std::optional<SetupCodes::Parsed> SetupCodes::parse(const QString &text)
{
    const QString trimmed = text.trimmed();

    // HomeKit QR payload: "X-HM://" + 9 base-36 digits (+ a 4-character setup id). The low 27 bits
    // of that number are the setup code.
    static const QRegularExpression qr(QStringLiteral("^X-HM://([0-9A-Z]{9})([0-9A-Z]{4})?$"),
                                       QRegularExpression::CaseInsensitiveOption);
    if (const auto m = qr.match(trimmed); m.hasMatch()) {
        bool ok = false;
        const quint64 payload = m.captured(1).toULongLong(&ok, 36);
        if (!ok)
            return std::nullopt;
        const QString digits = QStringLiteral("%1").arg(payload & 0x7FFFFFF, 8, 10, QLatin1Char('0'));
        if (digits.size() != 8 || forbiddenHomeKitCode(digits))
            return std::nullopt;
        return Parsed{ QStringLiteral("HomeKit"), homeKitFormat(digits) };
    }

    QString digits = trimmed;
    digits.remove(QRegularExpression(QStringLiteral("[\\s-]")));
    if (!QRegularExpression(QStringLiteral("^\\d+$")).match(digits).hasMatch())
        return std::nullopt;
    if (digits.size() == 8)
        return forbiddenHomeKitCode(digits) ? std::nullopt
                                            : std::optional(Parsed{ QStringLiteral("HomeKit"), homeKitFormat(digits) });
    // Matter manual pairing codes: 11 digits (printed 4-3-4) or 21.
    if (digits.size() == 11)
        return Parsed{ QStringLiteral("Matter"), digits.left(4) + QLatin1Char('-') + digits.mid(4, 3) + QLatin1Char('-') + digits.mid(7) };
    if (digits.size() == 21)
        return Parsed{ QStringLiteral("Matter"), digits };
    return std::nullopt;
}

QVariantList SetupCodes::entries() const
{
    QVariantList out;
    for (const Entry &e : m_entries)
        out << QVariantMap{ { QStringLiteral("key"), e.key }, { QStringLiteral("kind"), e.kind },
                            { QStringLiteral("note"), e.note }, { QStringLiteral("saved"), e.saved } };
    return out;
}

QString SetupCodes::kind(const QString &light) const
{
    const int i = find(light);
    return i < 0 ? QString() : m_entries[i].kind;
}

QString SetupCodes::note(const QString &light) const
{
    const int i = find(light);
    return i < 0 ? QString() : m_entries[i].note;
}

QString SetupCodes::reveal(const QString &light)
{
    const int i = find(light);
    if (i < 0)
        return {};
    QString error;
    const auto code = m_store->read(m_entries[i].key, &error);
    if (!code) {
        fail(error.isEmpty() ? tr("The code is missing from the Keychain.") : error);
        return {};
    }
    return QString::fromUtf8(*code);
}

bool SetupCodes::save(const QString &light, const QString &text, const QString &note)
{
    const QString key = keyFor(light);
    if (key.isEmpty()) {
        fail(tr("“%1” isn't a light's serial or MAC.").arg(light));
        return false;
    }
    const auto parsed = parse(text);
    if (!parsed) {
        fail(tr("That isn't a HomeKit code (123-45-678), a HomeKit QR payload (X-HM://…) or a Matter code "
                "(11 or 21 digits). Check for a typo."));
        return false;
    }
    // Replace any entry for the same light, even one filed under the other identifier.
    if (const int existing = find(light); existing >= 0) {
        QString ignored;
        if (m_entries[existing].key != key)
            m_store->remove(m_entries[existing].key, &ignored);
        m_entries.removeAt(existing);
    }
    QString error;
    if (!m_store->write(key, parsed->code.toUtf8(), &error)) {
        fail(error);
        return false;
    }
    m_entries.append({ key, parsed->kind, note.trimmed(), QDateTime::currentDateTime() });
    m_error.clear();
    saveIndex();
    return true;
}

bool SetupCodes::remove(const QString &light)
{
    const int i = find(light);
    if (i < 0)
        return false;
    QString error;
    if (!m_store->remove(m_entries[i].key, &error)) {
        fail(error);
        return false;
    }
    m_entries.removeAt(i);
    saveIndex();
    return true;
}

void SetupCodes::adopt(const QString &serial)
{
    const QString to = keyFor(serial);
    const int i = find(serial);
    if (i < 0 || to.size() != 12 || m_entries[i].key.size() == 12)
        return;
    QString error;
    const auto code = m_store->read(m_entries[i].key, &error);
    if (!code || !m_store->write(to, *code, &error))
        return;   // keep it under the suffix; still found by matching
    m_store->remove(m_entries[i].key, &error);
    m_entries[i].key = to;
    saveIndex();
}

void SetupCodes::saveIndex()
{
    if (m_persistent) {
        QVariantList list;
        for (const Entry &e : std::as_const(m_entries))
            list << QVariantMap{ { QStringLiteral("key"), e.key }, { QStringLiteral("kind"), e.kind },
                                 { QStringLiteral("note"), e.note }, { QStringLiteral("saved"), e.saved } };
        QSettings().setValue(kIndexKey, list);
    }
    ++m_revision;
    emit changed();
}

void SetupCodes::fail(const QString &message)
{
    m_error = message;
    ++m_revision;
    emit changed();
}

} // namespace lumen
