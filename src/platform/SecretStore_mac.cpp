#include "SecretStore.h"

#include <QObject>

#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>

namespace lumen {

namespace {

// Owns a Core Foundation object.
template <typename T>
struct CF
{
    T ref = nullptr;
    explicit CF(T r = nullptr) : ref(r) {}
    ~CF() { if (ref) CFRelease(ref); }
    CF(const CF &) = delete;
    CF &operator=(const CF &) = delete;
};

CFStringRef cfString(const QString &s)
{
    return s.toCFString();
}

QString message(OSStatus status)
{
    CF<CFStringRef> text(SecCopyErrorMessageString(status, nullptr));
    return text.ref ? QString::fromCFString(text.ref) : QObject::tr("Keychain error %1").arg(status);
}

// Generic-password items: one service, one account per secret.
class KeychainStore : public SecretStore
{
public:
    explicit KeychainStore(const QString &service) : m_service(service) {}

    bool supported() const override { return true; }

    std::optional<QByteArray> read(const QString &account, QString *error) override
    {
        CF<CFMutableDictionaryRef> query(baseQuery(account));
        CFDictionarySetValue(query.ref, kSecReturnData, kCFBooleanTrue);
        CFDictionarySetValue(query.ref, kSecMatchLimit, kSecMatchLimitOne);
        CFTypeRef result = nullptr;
        const OSStatus status = SecItemCopyMatching(query.ref, &result);
        CF<CFTypeRef> owned(result);
        if (status == errSecItemNotFound)
            return std::nullopt;
        if (status != errSecSuccess) {
            *error = message(status);
            return std::nullopt;
        }
        const auto data = static_cast<CFDataRef>(result);
        return QByteArray(reinterpret_cast<const char *>(CFDataGetBytePtr(data)), CFDataGetLength(data));
    }

    bool write(const QString &account, const QByteArray &secret, QString *error) override
    {
        CF<CFDataRef> data(CFDataCreate(nullptr, reinterpret_cast<const UInt8 *>(secret.constData()), secret.size()));
        CF<CFMutableDictionaryRef> query(baseQuery(account));
        CF<CFMutableDictionaryRef> update(CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks,
                                                                    &kCFTypeDictionaryValueCallBacks));
        CFDictionarySetValue(update.ref, kSecValueData, data.ref);
        OSStatus status = SecItemUpdate(query.ref, update.ref);
        if (status == errSecItemNotFound) {
            CFDictionarySetValue(query.ref, kSecValueData, data.ref);
            CF<CFStringRef> label(cfString(QObject::tr("Lumen light setup code")));
            CFDictionarySetValue(query.ref, kSecAttrLabel, label.ref);
            status = SecItemAdd(query.ref, nullptr);
        }
        if (status != errSecSuccess) {
            *error = message(status);
            return false;
        }
        return true;
    }

    bool remove(const QString &account, QString *error) override
    {
        CF<CFMutableDictionaryRef> query(baseQuery(account));
        const OSStatus status = SecItemDelete(query.ref);
        if (status != errSecSuccess && status != errSecItemNotFound) {
            *error = message(status);
            return false;
        }
        return true;
    }

private:
    CFMutableDictionaryRef baseQuery(const QString &account) const
    {
        CFMutableDictionaryRef q = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks,
                                                             &kCFTypeDictionaryValueCallBacks);
        CF<CFStringRef> service(cfString(m_service)), acct(cfString(account));
        CFDictionarySetValue(q, kSecClass, kSecClassGenericPassword);
        CFDictionarySetValue(q, kSecAttrService, service.ref);
        CFDictionarySetValue(q, kSecAttrAccount, acct.ref);
        return q;
    }

    QString m_service;
};

} // namespace

std::unique_ptr<SecretStore> SecretStore::system(const QString &service)
{
    return std::make_unique<KeychainStore>(service);
}

} // namespace lumen
