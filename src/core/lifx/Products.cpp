#include "Products.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace lumen::lifx {

namespace {

void applyFeatures(Product &p, const QJsonObject &f)
{
    auto flag = [&](const char *key, bool &out) {
        if (f.contains(QLatin1String(key)))
            out = f.value(QLatin1String(key)).toBool();
    };
    flag("color", p.color);
    flag("infrared", p.infrared);
    flag("hev", p.hev);
    flag("multizone", p.multizone);
    flag("matrix", p.matrix);
    flag("relays", p.relays);
    flag("buttons", p.buttons);

    const QJsonArray range = f.value(QLatin1String("temperature_range")).toArray();
    if (range.size() == 2) {
        p.kelvinMin = range.at(0).toInt();
        p.kelvinMax = range.at(1).toInt();
    }
}

QHash<quint64, Product> loadCatalog()
{
    QHash<quint64, Product> catalog;
    QFile file(QStringLiteral(":/lumen/lifx/products.json"));
    if (!file.open(QIODevice::ReadOnly))
        return catalog;

    for (const QJsonValue &vendorValue : QJsonDocument::fromJson(file.readAll()).array()) {
        const QJsonObject vendor = vendorValue.toObject();
        const auto vid = static_cast<quint32>(vendor.value(QLatin1String("vid")).toInt());
        const QJsonObject defaults = vendor.value(QLatin1String("defaults")).toObject();

        for (const QJsonValue &productValue : vendor.value(QLatin1String("products")).toArray()) {
            const QJsonObject obj = productValue.toObject();
            Product p;
            p.vendor = vid;
            p.pid = static_cast<quint32>(obj.value(QLatin1String("pid")).toInt());
            p.name = obj.value(QLatin1String("name")).toString();
            p.known = true;
            applyFeatures(p, defaults);
            applyFeatures(p, obj.value(QLatin1String("features")).toObject());
            catalog.insert((quint64(vid) << 32) | p.pid, p);
        }
    }
    return catalog;
}

} // namespace

Product lookupProduct(quint32 vendor, quint32 pid)
{
    static const QHash<quint64, Product> catalog = loadCatalog();
    if (auto it = catalog.constFind((quint64(vendor) << 32) | pid); it != catalog.cend())
        return *it;

    Product unknown;
    unknown.vendor = vendor;
    unknown.pid = pid;
    unknown.name = QStringLiteral("Unknown product %1").arg(pid);
    return unknown;
}

} // namespace lumen::lifx
