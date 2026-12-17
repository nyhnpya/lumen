# Operating-system services that differ per platform. Each has a portable header, one back end per
# platform, and a "not supported yet" fallback.
qt_add_library(lumen_platform STATIC
    WifiScanner.h WifiScanner.cpp
    WifiLink.h
    SetupSession.h SetupSession.cpp
    SecretStore.h
    SetupCodes.h SetupCodes.cpp
    LifxCloud.h LifxCloud.cpp
    Dock.h Dock.cpp
    HomeLocation.h HomeLocation.cpp
)

if(APPLE AND NOT IOS)
    enable_language(OBJCXX)
    target_sources(lumen_platform PRIVATE WifiScanner_mac.mm WifiLink_mac.mm SecretStore_mac.cpp Dock_mac.mm
                                          HomeLocation_mac.mm)
    target_link_libraries(lumen_platform PRIVATE "-framework CoreWLAN" "-framework Foundation" "-framework Security" "-framework AppKit"
                                                 "-framework CoreLocation")
elseif(LINUX AND NOT ANDROID)
    # Wi-Fi scanning through NetworkManager; the rest isn't done for Linux yet.
    target_sources(lumen_platform PRIVATE WifiScanner_linux.cpp WifiLink_none.cpp SecretStore_none.cpp Dock_none.cpp
                                          HomeLocation_none.cpp)
else()
    target_sources(lumen_platform PRIVATE WifiScanner_none.cpp WifiLink_none.cpp SecretStore_none.cpp Dock_none.cpp
                                          HomeLocation_none.cpp)
endif()

target_include_directories(lumen_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(lumen_platform PUBLIC lumen_core)
