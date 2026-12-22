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

# The data model: hub/home.idl is a copy of Lumen Hub's idl/home.idl, and must stay the same file.
# Where the hub's repository is beside this one (LUMEN_SERVER), the build checks it; and both builds
# read the model's version from its "MODEL_VERSION <major>.<minor>" line.
set(LUMEN_SERVER "${CMAKE_SOURCE_DIR}/../lumen-server" CACHE PATH "Lumen Hub's repository, for the data model check")
option(LUMEN_SKIP_IDL_CHECK "Build even if hub/home.idl differs from Lumen Hub's" OFF)
set(LUMEN_HUB_IDL "${LUMEN_SERVER}/idl/home.idl")
if(EXISTS "${LUMEN_HUB_IDL}" AND NOT LUMEN_SKIP_IDL_CHECK)
    file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/hub/home.idl" LUMEN_OUR_IDL)
    file(SHA256 "${LUMEN_HUB_IDL}" LUMEN_THEIR_IDL)
    if(NOT LUMEN_OUR_IDL STREQUAL LUMEN_THEIR_IDL)
        message(FATAL_ERROR "src/core/hub/home.idl differs from Lumen Hub's ${LUMEN_HUB_IDL}. "
                            "Copy the hub's over it (the data model is the hub's), or build with "
                            "-DLUMEN_SKIP_IDL_CHECK=ON.")
    endif()
elseif(NOT EXISTS "${LUMEN_HUB_IDL}")
    message(STATUS "Lumen Hub's repository isn't at ${LUMEN_SERVER}: hub/home.idl not checked against it")
endif()
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/hub/home.idl" LUMEN_MODEL_LINE REGEX "MODEL_VERSION [0-9]+\\.[0-9]+")
string(REGEX MATCH "MODEL_VERSION ([0-9]+)\\.([0-9]+)" LUMEN_MODEL_MATCH "${LUMEN_MODEL_LINE}")
if(NOT LUMEN_MODEL_MATCH)
    message(FATAL_ERROR "hub/home.idl has no \"MODEL_VERSION <major>.<minor>\" line")
endif()
target_compile_definitions(lumen_core PUBLIC LUMEN_MODEL_MAJOR=${CMAKE_MATCH_1} LUMEN_MODEL_MINOR=${CMAKE_MATCH_2})
message(STATUS "Lumen data model ${CMAKE_MATCH_1}.${CMAKE_MATCH_2}")

# Lumen Hub over Nexus DDS, when the Nexus SDK (0.8 or later) is installed. Without it, HubBus_none
# stands in and Lumen talks to the lights directly.
# On the iPad the hub is the only way to the lights, so Nexus is required: an iOS build of the SDK,
# named with -Dnexus_DIR=<prefix>/lib/cmake/nexus (its nexus-gen is the Mac's, run while building).
if(IOS)
    find_package(nexus 0.8 REQUIRED NO_CMAKE_FIND_ROOT_PATH)
else()
    find_package(nexus 0.8 QUIET)
endif()
if(nexus_FOUND)
    nexus_dds_generate(LUMEN_HOME_TYPES hub/home.idl)
    target_sources(lumen_core PRIVATE hub/HubBus.cpp ${LUMEN_HOME_TYPES})
    target_include_directories(lumen_core PRIVATE ${NEXUS_DDS_GEN_DIR})
    target_link_libraries(lumen_core PRIVATE nexus::dds)
    # On iOS no library is loaded at run time: an SDK that has the DDS Security plugins as a static library (and
    # the OpenSSL they use) has them linked in, and HubBus registers them before it joins.
    if(IOS AND EXISTS "${nexus_DIR}/../../libnexus_security_static.a")
        target_link_libraries(lumen_core PRIVATE "${nexus_DIR}/../../libnexus_security_static.a"
                                                 "${nexus_DIR}/../../libnexus_crypto_ios.a")
        target_compile_definitions(lumen_core PRIVATE LUMEN_STATIC_SECURITY=1)
        message(STATUS "Lumen Hub: with DDS Security linked in")
    endif()
    message(STATUS "Lumen Hub: with Nexus DDS ${nexus_VERSION}")
else()
    target_sources(lumen_core PRIVATE hub/HubBus_none.cpp)
    message(STATUS "Lumen Hub: no Nexus SDK; direct to the lights only")
endif()

target_include_directories(lumen_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(lumen_core PUBLIC Qt6::Core Qt6::Network)
