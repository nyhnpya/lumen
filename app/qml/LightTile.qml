import QtQuick
import QtQuick.Controls
import LumenApp

// One bulb on Home: its light pooling in the tile, an orb, name and state, and a power switch.
// Tapping the tile opens the bulb's controls.
Item {
    id: tile

    required property var device
    property bool selected: false
    property var dragHost: null   // Home: drag this light onto others to copy its look
    readonly property bool lit: device.online && device.powered
    signal opened()

    implicitWidth: 168
    implicitHeight: 156
    opacity: !device.online ? 0.55 : dragger.active ? 0.5 : 1

    DragHandler {
        id: dragger
        target: null
        enabled: tile.dragHost !== null && tile.device.online
        // Once dragging, Home's scrolling can't take the pointer back.
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        onActiveChanged: active ? tile.dragHost.beginDrag({ name: tile.device.label || tile.device.serial,
                                                            serials: [tile.device.serial],
                                                            color: tile.device.color, lit: tile.lit }, dragger)
                                : tile.dragHost.endDrag()
    }
    transform: Translate {
        y: area.containsMouse ? -2 : 0
        Behavior on y { NumberAnimation { duration: 200 } }
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusLg
        color: Theme.surface
        border.color: tile.selected ? Theme.accent : area.containsMouse ? Theme.lineStrong : Theme.line
        clip: true
        Behavior on border.color { ColorAnimation { duration: 400 } }

        Glow {
            x: parent.width / 2 - width / 2
            y: parent.height * 0.35 - height / 2
            width: parent.width * 1.6
            height: width
            color: tile.device.color
            strength: tile.lit ? 0.18 + tile.device.brightness * 0.5 : 0
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: tile.opened()
    }

    Orb {
        x: 16
        y: 18
        color: tile.device.color
        lit: tile.lit
        brightness: tile.device.brightness
    }

    GlowSwitch {
        anchors.top: parent.top
        anchors.topMargin: 18
        anchors.right: parent.right
        anchors.rightMargin: 14
        checked: tile.device.targetPowered
        pending: tile.device.powerPending
        enabled: tile.device.online
        onClicked: App.manager.setPower(tile.device.serial, !tile.device.targetPowered)
        Accessible.name: "Power " + nameText.text
    }

    Column {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        spacing: 2

        Text {
            id: nameText
            width: parent.width
            elide: Text.ElideRight
            text: tile.device.label || tile.device.serial
            color: tile.lit ? Theme.text : Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeBody
            font.weight: Font.DemiBold
        }
        Text {
            width: parent.width
            elide: Text.ElideRight
            text: App.describe(tile.device)
            color: !tile.device.remembered && (tile.device.lastFailure || !tile.device.online) ? Theme.crit : Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeMeta
            font.features: { "tnum": 1 }
        }
    }

    DropTarget {
        host: tile.dragHost
        serials: [tile.device.serial]
        name: tile.device.label || tile.device.serial
    }

    // Keyboard: the tile itself takes focus and opens on Enter/Space.
    activeFocusOnTab: true
    Keys.onReturnPressed: opened()
    Keys.onSpacePressed: opened()
    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        radius: Theme.radiusLg + 3
        color: "transparent"
        border.color: Theme.accent
        border.width: 2
        visible: tile.activeFocus
    }
}
