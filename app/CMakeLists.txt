qt_add_executable(lumen main.cpp)

set_source_files_properties(qml/Theme.qml qml/App.qml qml/Clock.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(lumen
    URI LumenApp
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/Clock.qml
        qml/App.qml
        # Design system
        qml/Glow.qml
        qml/Orb.qml
        qml/Icon.qml
        qml/FocusRing.qml
        qml/GlowSwitch.qml
        qml/LumenButton.qml
        qml/LumenSlider.qml
        qml/Chip.qml
        qml/ColorWheel.qml
        qml/NumberField.qml
        qml/LumenCombo.qml
        qml/LumenField.qml
        qml/TouchSelection.qml
        qml/TimerCard.qml
        qml/TimerSetPopup.qml
        qml/TimerAlarm.qml
        qml/PanelKeyboard.qml
        qml/DashboardView.qml
        qml/EnergyView.qml
        qml/MoreView.qml
        qml/WeatherCard.qml
        qml/WeatherAddPopup.qml
        qml/WeatherSky.qml
        qml/ComputersView.qml
        qml/HubQuietBanner.qml
        qml/ModelMismatchBanner.qml
        qml/MissingComputersBanner.qml
        qml/SceneEditor.qml
        qml/Panel.qml
        qml/Pill.qml
        qml/SignalBars.qml
        # Shell and views
        qml/AmbientLayer.qml
        qml/Rail.qml
        qml/HomeView.qml
        qml/AutomationsView.qml
        qml/ScheduleEditor.qml
        qml/MomentPicker.qml
        qml/OnNowStrip.qml
        qml/RoomTile.qml
        qml/RoomBand.qml
        qml/DropTarget.qml
        qml/CopyBar.qml
        qml/MenuBarPanel.qml
        qml/LightTile.qml
        qml/BulbDrawer.qml
        qml/AuditView.qml
        qml/WorkbenchView.qml
        qml/DeviceTable.qml
        qml/Inspector.qml
        qml/PacketLogPanel.qml
        qml/SettingsView.qml
        qml/RemoteView.qml
        qml/RoundButton.qml
        qml/ClimateView.qml
        qml/ScenesView.qml
        qml/SceneCard.qml
        qml/SetupNetworks.qml
        qml/SetupCodeRow.qml
        qml/SetupWizard.qml
        qml/RoomPicker.qml
        qml/LightPicker.qml
        qml/NetworkPicker.qml
        qml/CopyButton.qml
)

# Bricolage Grotesque, Figtree and JetBrains Mono, all SIL Open Font License (licences alongside).
qt_add_resources(lumen lumen_fonts
    PREFIX /lumen
    FILES fonts/BricolageGrotesque.ttf fonts/Figtree.ttf fonts/JetBrainsMono.ttf
)

# App icon, drawn in icon/lumen.svg; icon/make-icon.sh regenerates the .icns and .png from it.
qt_add_resources(lumen lumen_icon
    PREFIX /lumen
    BASE icon
    FILES icon/lumen.png icon/menubar.png icon/menubar@2x.png
)
if(APPLE)
    target_sources(lumen PRIVATE icon/lumen.icns)
    set_source_files_properties(icon/lumen.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
endif()

# The build number: 0 for development builds; release packages pass the counter in
# tools/build_number.macos (tools/package-mac.sh), so each installer can be told apart.
set(LUMEN_BUILD 0 CACHE STRING "Release build number (tools/build_number.macos)")
target_compile_definitions(lumen PRIVATE LUMEN_VERSION="${PROJECT_VERSION}" LUMEN_BUILD=${LUMEN_BUILD})

set_target_properties(lumen PROPERTIES
    # "Lumen Home" (Lumen Home.app) on the Mac, lumen-home elsewhere. The bundle id and the
    # application name Qt files settings under stay com.federateddesigns.lumen and "Lumen".
    OUTPUT_NAME "$<IF:$<PLATFORM_ID:Darwin>,Lumen Home,lumen-home>"
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in
    MACOSX_BUNDLE_GUI_IDENTIFIER com.federateddesigns.lumen
    MACOSX_BUNDLE_BUNDLE_VERSION ${LUMEN_BUILD}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(lumen PRIVATE lumen_core lumen_platform Qt6::Gui Qt6::Quick Qt6::QuickControls2)
