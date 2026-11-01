#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>

#include <memory>
#include <optional>

namespace lumen {

// Small secrets kept in the operating system's credential store (the Keychain on macOS), as
// items of one service keyed by account name. Never falls back to a plain file: where there is no
// credential store, supported() is false and writes fail.
class SecretStore
{
public:
    virtual ~SecretStore() = default;

    virtual bool supported() const = 0;
    // nullopt when there is no item; `error` is set only for real failures.
    virtual std::optional<QByteArray> read(const QString &account, QString *error) = 0;
    virtual bool write(const QString &account, const QByteArray &secret, QString *error) = 0;
    virtual bool remove(const QString &account, QString *error) = 0;

    // The platform's store for `service`, e.g. "com.federateddesigns.lumen.setup-codes".
    static std::unique_ptr<SecretStore> system(const QString &service);
};

// In memory only, for tests.
class MemorySecretStore : public SecretStore
{
public:
    bool supported() const override { return true; }
    std::optional<QByteArray> read(const QString &account, QString *) override
    {
        if (!m_items.contains(account))
            return std::nullopt;
        return m_items.value(account);
    }
    bool write(const QString &account, const QByteArray &secret, QString *) override
    {
        m_items.insert(account, secret);
        return true;
    }
    bool remove(const QString &account, QString *) override
    {
        m_items.remove(account);
        return true;
    }

private:
    QHash<QString, QByteArray> m_items;
};

} // namespace lumen
