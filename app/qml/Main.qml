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
    // A touch screen: a wall panel, or an iPad (which brings its own keyboard).
    readonly property bool touch: panel || Qt.platform.os === "ios"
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

        // The order is Rail.sections'. Only Home and the screen being shown are built: a screen that's
        // out of sight would still redraw for every change the hub sends, and at startup, as the whole home
        // arrives, that kept Lumen too busy to answer a click (2026-12-29). Each other screen is built when
        // it's opened and let go when another is.
        DashboardView {
            narrow: window.narrow
            onOpenSection: index => rail.current = index
        }
        Screen {
            HomeView {
                narrow: window.narrow
                selectedSerial: drawer.opened && drawer.device ? drawer.device.serial : ""
                onOpenDevice: device => drawer.openLight(device)
                onOpenGroup: (title, lights) => drawer.openGroup(title, lights)
            }
        }
        Screen {
            ClimateView {
                narrow: window.narrow
            }
        }
        Screen {
            RemoteView {
                narrow: window.narrow
            }
        }
        Screen {
            EnergyView {
                narrow: window.narrow
            }
        }
        Screen {
            needsHub: false
            MoreView {
                narrow: window.narrow
                panel: window.touch
                onOpenSection: index => rail.current = index
            }
        }
        Screen {
            ScenesView {
                narrow: window.narrow
            }
        }
        Screen {
            AutomationsView {
                narrow: window.narrow
            }
        }
        Screen {
            needsHub: false
            SettingsView {
                narrow: window.narrow
            }
        }
        Screen {
            needsHub: false
            WorkbenchView {
                narrow: window.narrow
                Component.onCompleted: {
                    if (window.workbenchDevice)
                        show(window.workbenchDevice)
                    window.workbenchDevice = null   // opened from More next time, it shows no light
                }
            }
        }
        Screen {
            needsHub: false
            AuditView {
                narrow: window.narrow
                onOpenInWorkbench: device => window.openWorkbench(device)
            }
        }
        Screen {
            ComputersView {
                narrow: window.narrow
            }
        }
    }

    // A screen of the StackLayout, built only while it's the one shown (see above).
    // A screen that shows the home says only that Lumen Hub isn't there while it isn't (App.hubOffline): DDS or
    // nothing. More, Settings and the engineering screens stay usable (needsHub: false).
    component Screen: Loader {
        default property Component screen
        property bool needsHub: true
        active: StackLayout.isCurrentItem
        sourceComponent: needsHub && App.hubOffline ? notConnected : screen
    }

    Component {
        id: notConnected
        Item {
            Column {
                anchors.centerIn: parent
                width: Math.min(parent.width - 2 * Theme.gutterNarrow, 420)
                spacing: 12
                Orb {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 44
                    height: 44
                    lit: false
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: "Not connected to Lumen Hub"
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: 24
                    font.weight: Font.DemiBold
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: App.hub.viaRelay ? "Lumen Home reaches your home only through the hub, by the relay at " + App.hub.relay
                                             + ". It comes back here as soon as the hub answers."
                                           : "Lumen Home reaches your home only through the hub. It comes back here as soon as the hub answers."
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                    lineHeight: 1.2
                }
            }
        }
    }

    // The Workbench opened on a light, from the drawer or the Audit: it's built as it opens, with this light.
    property var workbenchDevice: null
    function openWorkbench(device) {
        if (rail.current === 9 && views.children[9].item) {
            views.children[9].item.show(device)
            return
        }
        workbenchDevice = device
        rail.current = 9
    }

    BulbDrawer {
        id: drawer
        narrow: window.narrow
        onOpenInWorkbench: device => {
            close()
            window.openWorkbench(device)
        }
    }

    Shortcut { sequence: "Escape"; enabled: drawer.opened; onActivated: drawer.close() }

    // Back to Home when no one has touched Lumen for a while (Settings → Screen → Back to Home
    // after; 0 never). The light drawer closes with it. An editor or any other popup that's open
    // gets four times as long first, so a pause in the middle of an edit doesn't lose the work.
    readonly property int homeAfterMs: App.config
                                       ? (App.config.revision, App.config.value("returnHomeAfterS")) * 1000 : 30000
    property double lastActive: Date.now()
    Connections {
        target: App.activity
        function onActive() {
            window.lastActive = Date.now()
            window.wake()
        }
    }

    // The screen saver, once Home has sat untouched for a while (Settings → Screen → Screen saver
    // after; 0 never): counted from the last touch or from arriving at Home, whichever is later.
    // Any touch, click, key or scroll wakes it to Home; wake() is there for a presence sensor too.
    readonly property int saverAfterMs: App.config
                                        ? (App.config.revision, App.config.value("screenSaverAfterS")) * 1000 : 60000
    property double homeSince: Date.now()
    Connections {
        target: rail
        function onCurrentChanged() {
            if (rail.current === 0)
                window.homeSince = Date.now()
        }
    }
    function sleepIfIdle() {
        if (saverAfterMs <= 0 || saver.shown)
            return
        if (Date.now() - Math.max(lastActive, homeSince) < saverAfterMs)
            return
        const typing = window.activeFocusItem !== null && window.activeFocusItem.cursorVisible !== undefined
        if (rail.current === 0 && !drawer.opened && App.activity.openPopups(window, null) === 0 && !typing)
            saver.shown = true
    }
    function wake() {
        if (saver.shown) {
            saver.shown = false
            window.homeSince = Date.now()
        }
    }
    Timer {
        interval: 1000
        repeat: true
        running: (window.homeAfterMs > 0 || window.saverAfterMs > 0) && App.activity !== null
        onTriggered: {
            window.returnHomeIfIdle()
            window.sleepIfIdle()
        }
    }
    function returnHomeIfIdle() {
        if (homeAfterMs <= 0)
            return
        const others = App.activity.openPopups(window, drawer)
        const wait = others > 0 ? 4 * homeAfterMs : homeAfterMs
        if (Date.now() - lastActive < wait)
            return
        const typing = window.activeFocusItem !== null && window.activeFocusItem.cursorVisible !== undefined
        if (rail.current === 0 && !drawer.opened && others === 0 && !typing)
            return
        App.activity.closePopups(window)
        views.forceActiveFocus()   // out of any text field: the on-screen keyboard goes away
        rail.current = 0
    }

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
    ScreenSaver {
        id: saver
        parent: Overlay.overlay.parent
        z: Overlay.overlay.z + 1.5
        width: window.width
        height: window.height
        onTouched: window.wake()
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
    // Not on an iPad: it has no menu bar, and a second window isn't for it.
    Loader {
        id: desktop
        active: Qt.platform.os !== "ios"
        readonly property bool panelShown: item !== null && item.menuPanel.visible
        sourceComponent: Item {
            readonly property alias menuPanel: menuPanel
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
        }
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
            if (!window.visible && !desktop.panelShown && Date.now() - window.trayClickedAt > 800)
                window.showWindow()
        }
    }
}
