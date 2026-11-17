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
    hub/HubBus.h
    hub/HubLink.h hub/HubLink.cpp
)

# Official catalog from github.com/LIFX/products; refresh it by re-downloading products.json.
qt_add_resources(lumen_core lumen_products
    PREFIX /lumen/lifx
    BASE lifx/data
    FILES lifx/data/products.json
)

# Lumen Hub over Nexus DDS, when the Nexus SDK (0.8 or later) is installed. Without it, HubBus_none
# stands in and Lumen talks to the lights directly. hub/home.idl is a copy of lumen-hub's idl/home.idl.
find_package(nexus 0.8 QUIET)
if(nexus_FOUND)
    nexus_dds_generate(LUMEN_HOME_TYPES hub/home.idl)
    target_sources(lumen_core PRIVATE hub/HubBus.cpp ${LUMEN_HOME_TYPES})
    target_include_directories(lumen_core PRIVATE ${NEXUS_DDS_GEN_DIR})
    target_link_libraries(lumen_core PRIVATE nexus::dds)
    message(STATUS "Lumen Hub: with Nexus DDS ${nexus_VERSION}")
else()
    target_sources(lumen_core PRIVATE hub/HubBus_none.cpp)
    message(STATUS "Lumen Hub: no Nexus SDK; direct to the lights only")
endif()

target_include_directories(lumen_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(lumen_core PUBLIC Qt6::Core Qt6::Network)
