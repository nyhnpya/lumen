#include "SecretStore.h"

#include <QObject>

namespace lumen {

namespace {

// Windows (Credential Manager), Linux (Secret Service) and Android (Keystore) are still to do.
class UnsupportedStore : public SecretStore
{
public:
    bool supported() const override { return false; }
    std::optional<QByteArray> read(const QString &, QString *) override { return std::nullopt; }
    bool write(const QString &, const QByteArray &, QString *error) override
    {
        *error = QObject::tr("Saving secrets isn't supported on this platform yet.");
        return false;
    }
    bool remove(const QString &, QString *) override { return true; }
};

} // namespace

std::unique_ptr<SecretStore> SecretStore::system(const QString &)
{
    return std::make_unique<UnsupportedStore>();
}

} // namespace lumen
