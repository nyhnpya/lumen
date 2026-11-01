qt_add_executable(lumen main.cpp)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(lumen
    URI LumenApp
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/DeviceRow.qml
        qml/GlowSwitch.qml
)

set_target_properties(lumen PROPERTIES
    OUTPUT_NAME Lumen
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in
    MACOSX_BUNDLE_GUI_IDENTIFIER com.federateddesigns.lumen
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(lumen PRIVATE lumen_core Qt6::Gui Qt6::Quick Qt6::QuickControls2)
