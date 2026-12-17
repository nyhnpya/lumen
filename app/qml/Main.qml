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
    title: "Lumen Home"
    color: Theme.ink
    font.family: Theme.fontBody

    readonly property bool narrow: width < Theme.narrowWidth
    // Wall panel (--panel): a touch screen with no keyboard. An on-screen keyboard rises for text
    // fields, and More keeps the engineering tools folded away.
    property bool panel: false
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

    // A screen opened from More gets a way back to it.
    readonly property var openedFrom: rail.sections[rail.current] && rail.sections[rail.current].under !== undefined
                                      ? rail.sections[rail.sections[rail.current].under] : null
    Item {
        id: backBar
        x: views.x
        width: views.width
        height: window.openedFrom ? 52 : 0
        visible: height > 0
        transform: Translate { y: -window.lift }

        LumenButton {
            x: window.narrow ? Theme.gutterNarrow - 8 : Theme.gutter - 8
            anchors.bottom: parent.bottom
            kind: "ghost"
            leftPadding: 10
            text: window.openedFrom ? "‹  " + window.openedFrom.name : ""
            onClicked: rail.current = rail.sections[rail.current].under
            Accessible.name: "Back to " + text
        }
    }

    StackLayout {
        id: views
        x: window.narrow ? 0 : rail.width
        y: backBar.height
        width: window.width - x
        height: (window.narrow ? window.height - rail.height : window.height) - y
        currentIndex: rail.current
        transform: Translate { y: -window.lift }

        // The order is Rail.sections'.
        DashboardView {
            narrow: window.narrow
            onOpenSection: index => rail.current = index
        }
        HomeView {
            narrow: window.narrow
            selectedSerial: drawer.opened && drawer.device ? drawer.device.serial : ""
            onOpenDevice: device => drawer.openLight(device)
            onOpenGroup: (title, lights) => drawer.openGroup(title, lights)
        }
        ClimateView {
            narrow: window.narrow
        }
        RemoteView {
            narrow: window.narrow
        }
        EnergyView {
            narrow: window.narrow
        }
        MoreView {
            narrow: window.narrow
            panel: window.panel
            onOpenSection: index => rail.current = index
        }
        ScenesView {
            narrow: window.narrow
        }
        AutomationsView {
            narrow: window.narrow
        }
        SettingsView {
            narrow: window.narrow
        }
        WorkbenchView {
            id: workbench
            narrow: window.narrow
        }
        AuditView {
            narrow: window.narrow
            onOpenInWorkbench: device => {
                rail.current = 9
                workbench.show(device)
            }
        }
        ComputersView {
            narrow: window.narrow
        }
    }

    BulbDrawer {
        id: drawer
        narrow: window.narrow
        onOpenInWorkbench: device => {
            close()
            rail.current = 9
            workbench.show(device)
        }
    }

    Shortcut { sequence: "Escape"; enabled: drawer.opened; onActivated: drawer.close() }

    // Wall panel: the on-screen keyboard, over everything (popups included). While it's up, the
    // views and popups slide up just enough to keep the field being typed in above it. Popups live
    // in Overlay.overlay, which Qt keeps at z 1000001, so the keyboard sits above that.
    Loader {
        id: keyboard
        active: window.panel
        parent: Overlay.overlay.parent
        z: Overlay.overlay.z + 1
        width: window.width
        height: window.height
        source: "PanelKeyboard.qml"
    }
    // A timer gone off: over everything, keyboard included, on every screen.
    TimerAlarm {
        parent: Overlay.overlay.parent
        z: Overlay.overlay.z + 2
        width: window.width
        height: window.height
    }

    property real lift: 0
    Behavior on lift { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
    function updateLift() {
        const board = keyboard.item
        const field = window.activeFocusItem
        if (!board || !board.active || !field) {
            lift = 0
        } else {
            // Where the field is with nothing lifted (the scene position includes the lift).
            const r = field.mapToItem(null, 0, 0, field.width, field.height)
            const bottom = r.y + r.height + lift
            lift = Math.max(0, Math.min(board.boardHeight, bottom + 16 - (window.height - board.boardHeight)))
        }
    }
    onActiveFocusItemChanged: updateLift()
    Connections {
        target: keyboard.item
        function onActiveChanged() { window.updateLift() }
        function onBoardHeightChanged() { window.updateLift() }
    }
    Binding {
        target: Overlay.overlay
        property: "transform"
        value: Translate { y: -window.lift }
        when: window.panel
    }
    // A tap away from the field being typed in puts the keyboard away. Watched from the
    // keyboard's layer, above everything, so the tap still reaches whatever is under it.
    TapHandler {
        enabled: window.panel && keyboard.item !== null && keyboard.item.active
        parent: keyboard
        onTapped: (point) => {
            const field = window.activeFocusItem
            const onBoard = point.position.y > window.height - keyboard.item.boardHeight
            if (field && !onBoard && !field.contains(field.mapFromItem(null, point.scenePosition)))
                views.forceActiveFocus()
        }
    }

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
        tooltip: "Lumen Home"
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
