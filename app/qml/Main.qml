import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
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
            onOpenDevice: device => { drawer.device = device; drawer.open() }
        }
        PlaceholderView {
            title: "Scenes"
            detail: "Lumen scenes with per-bulb transitions, synced with LIFX Cloud so Alexa and the LIFX app can use them. Coming in step 5."
        }
        WorkbenchView {
            id: workbench
            narrow: window.narrow
        }
        PlaceholderView {
            title: "Audit"
            detail: "Offline devices, weak signal, naming collisions, LAN/Cloud mismatches, and Apple Home and Alexa visibility. Coming in step 6."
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
            rail.current = 2
            workbench.show(device.serial)
        }
    }

    Shortcut { sequence: "Escape"; enabled: drawer.opened; onActivated: drawer.close() }
}
