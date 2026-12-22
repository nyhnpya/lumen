#include "Device.h"

#include "lifx/Color.h"

#include <QCollator>

namespace lumen {

Device::Device(const lifx::Serial &serial, const lifx::Endpoint &endpoint, QObject *parent)
    : QObject(parent)
    , m_serial(serial)
    , m_endpoint(endpoint)
    , m_lastSeen(QDateTime::currentDateTime())
{
}

QString Device::color() const
{
    return lifx::displayColor(m_color);
}

#if defined(Q_OS_IOS)
namespace {

// Qt for iOS is built without ICU, and without it QCollator has no numeric mode: "Light 10" would
// sort before "Light 2". So on iOS: runs of digits compare by value, the rest case-insensitively.
int naturalCompare(const QString &a, const QString &b)
{
    qsizetype i = 0;
    qsizetype j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i].isDigit() && b[j].isDigit()) {
            while (i < a.size() - 1 && a[i] == u'0' && a[i + 1].isDigit())
                ++i;
            while (j < b.size() - 1 && b[j] == u'0' && b[j + 1].isDigit())
                ++j;
            qsizetype ei = i;
            qsizetype ej = j;
            while (ei < a.size() && a[ei].isDigit())
                ++ei;
            while (ej < b.size() && b[ej].isDigit())
                ++ej;
            if (ei - i != ej - j)
                return ei - i < ej - j ? -1 : 1;   // fewer digits, smaller number
            const int c = QStringView(a).sliced(i, ei - i).compare(QStringView(b).sliced(j, ej - j));
            if (c != 0)
                return c < 0 ? -1 : 1;
            i = ei;
            j = ej;
        } else {
            const char32_t x = a[i].toCaseFolded().unicode();
            const char32_t y = b[j].toCaseFolded().unicode();
            if (x != y)
                return x < y ? -1 : 1;
            ++i;
            ++j;
        }
    }
    if (i < a.size())
        return 1;
    if (j < b.size())
        return -1;
    return 0;
}

} // namespace
#endif

int compareNames(const QString &a, const QString &b)
{
#if defined(Q_OS_IOS)
    return naturalCompare(a, b);
#else
    static const QCollator collator = [] {
        QCollator c;
        c.setNumericMode(true);
        c.setCaseSensitivity(Qt::CaseInsensitive);
        return c;
    }();
    return collator.compare(a, b);
#endif
}

} // namespace lumen
