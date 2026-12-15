import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Qt.labs.platform as Platform
import LumenApp

// The app shell: ambient light behind everything, the section rail, and one working canvas.
// main.cpp fills in the App singleton before this loads.
ApplicationWindow {
    id: window

    width: 1200
    height: 820
    minimumWidth: 360
    minimumHeight: 480
    visible: true
    title: "Lumen"
    color: Theme.ink
    font.family: Theme.fontBody

    readonly property bool narrow: width < Theme.narrowWidth
    property alias section: rail.current

    AmbientLayer {
        anchors.fill: parent
        colors: App.rooms.litColors
    }

    Rail {
        id: rail
        narrow: window.narrow
        z: 2
        x: 0
        y: window.narrow ? window.height - height : 0
        width: window.narrow ? window.width : implicitWidth
        height: window.narrow ? implicitHeight : window.height
    }

    StackLayout {
        id: views
        x: window.narrow ? 0 : rail.width
        width: window.width - x
        height: window.narrow ? window.height - rail.height : window.height
        currentIndex: rail.current

        HomeView {
            narrow: window.narrow
            selectedSerial: drawer.opened && drawer.device ? drawer.device.serial : ""
            onOpenDevice: device => drawer.openLight(device)
            onOpenGroup: (title, lights) => drawer.openGroup(title, lights)
        }
        ScenesView {
            narrow: window.narrow
        }
        AutomationsView {
            narrow: window.narrow
        }
        ClimateView {
            narrow: window.narrow
        }
        RemoteView {
            narrow: window.narrow
        }
        WorkbenchView {
            id: workbench
            narrow: window.narrow
        }
        AuditView {
            narrow: window.narrow
            onOpenInWorkbench: device => {
                rail.current = 5
                workbench.show(device)
            }
        }
        SettingsView {
            narrow: window.narrow
        }
    }

    BulbDrawer {
        id: drawer
        narrow: window.narrow
        onOpenInWorkbench: device => {
            close()
            rail.current = 5
            workbench.show(device)
        }
    }

    Shortcut { sequence: "Escape"; enabled: drawer.opened; onActivated: drawer.close() }

    // Menu bar: an icon that drops down the rooms panel. Closing this window leaves Lumen running
    // there (main.cpp); "Open Lumen" in the panel, or clicking the Dock icon, brings it back.
    function showWindow() {
        window.show()
        window.raise()
        App.dock.activate()
        window.requestActivate()
    }

    property real trayClickedAt: 0
    Platform.SystemTrayIcon {
        id: tray
        visible: true
        icon.source: "qrc:/lumen/menubar.png"
        icon.mask: true   // a template image, tinted by macOS for light and dark menu bars
        tooltip: "Lumen"
        onActivated: {
            window.trayClickedAt = Date.now()
            menuPanel.toggleUnder(tray.geometry)
        }
    }
    MenuBarPanel {
        id: menuPanel
        onOpenLumen: window.showWindow()
    }

    // Clicking the Dock icon with the window closed: macOS reports Lumen active again. Wait a
    // moment so a click on the menu bar icon (which also activates Lumen) isn't mistaken for it.
    Connections {
        target: Qt.application
        function onStateChanged() {
            if (Qt.application.state === Qt.ApplicationActive && !window.visible && App.dock.shown)
                reopen.restart()
        }
    }
    Timer {
        id: reopen
        interval: 250
        onTriggered: {
            if (!window.visible && !menuPanel.visible && Date.now() - window.trayClickedAt > 800)
                window.showWindow()
        }
    }
}
