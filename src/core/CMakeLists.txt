# UI-free LIFX protocol core. Everything here must be testable without a window.
qt_add_library(lumen_core STATIC
    lifx/Packet.h lifx/Packet.cpp
    lifx/Messages.h lifx/Messages.cpp
    lifx/LanClient.h lifx/LanClient.cpp
    lifx/Discovery.h lifx/Discovery.cpp
    lifx/Products.h lifx/Products.cpp
    lifx/Color.h lifx/Color.cpp
    lifx/PacketLog.h lifx/PacketLog.cpp
    devices/Device.h devices/Device.cpp
    devices/DeviceManager.h devices/DeviceManager.cpp
    devices/DeviceListModel.h devices/DeviceListModel.cpp
    devices/RoomListModel.h devices/RoomListModel.cpp
    devices/LookCopier.h devices/LookCopier.cpp
    devices/KnownDevices.h devices/KnownDevices.cpp
    devices/Qos.h
    Config.h Config.cpp
    audit/Audit.h audit/Audit.cpp
    integrations/AttGateway.h integrations/AttGateway.cpp
    scenes/SceneStore.h scenes/SceneStore.cpp
)

# Official catalog from github.com/LIFX/products; refresh it by re-downloading products.json.
qt_add_resources(lumen_core lumen_products
    PREFIX /lumen/lifx
    BASE lifx/data
    FILES lifx/data/products.json
)

target_include_directories(lumen_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(lumen_core PUBLIC Qt6::Core Qt6::Network)
