#pragma once

#include <QString>

namespace lumen::lifx {

// Capabilities from LIFX's official products.json (github.com/LIFX/products), embedded as a resource.
struct Product
{
    quint32 vendor = 0;
    quint32 pid = 0;
    QString name;
    bool known = false;
    bool color = false;
    bool infrared = false;
    bool hev = false;
    bool multizone = false;
    bool matrix = false;
    bool relays = false;
    bool buttons = false;
    int kelvinMin = 0;
    int kelvinMax = 0;
};

// Returns a Product with known == false (and a generated name) for ids missing from the catalog.
Product lookupProduct(quint32 vendor, quint32 pid);

} // namespace lumen::lifx
