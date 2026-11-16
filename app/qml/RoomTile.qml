import QtQuick
import QtQuick.Controls
import LumenApp

// A room on Home, drawn like a bulb tile: its lights' colours pooling in the tile, a cluster of
// orbs, name and state, and a power switch for the whole room. Tapping the tile opens the room's
// controls; the chevron expands the room to show its lights.
Item {
    id: tile

    required property var room
    property bool expanded: false
    property var dragHost: null   // Home: drag this room onto lights or rooms to copy its look
    readonly property var colors: room.litColors.slice(0, 3)
    readonly property bool lit: colors.length > 0
    readonly property bool reachable: room.count > room.offlineCount
    readonly property var serials: room.devices.map(d => d.serial)
    signal opened()
    signal toggled()

    implicitWidth: 168
    implicitHeight: 156
    opacity: !reachable ? 0.55 : dragger.active ? 0.5 : 1

    // Dragged, the room gives the look of its brightest light that's on.
    DragHandler {
        id: dragger
        target: null
        enabled: tile.dragHost !== null && tile.reachable
        // Once dragging, Home's scrolling can't take the pointer back.
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        onActiveChanged: active ? tile.dragHost.beginDrag({ name: tile.room.name, serials: tile.serials,
                                                            color: tile.lit ? tile.colors[0] : Theme.unlit, lit: tile.lit },
                                                          dragger)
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
        border.color: tile.expanded ? Theme.accent : area.containsMouse ? Theme.lineStrong : Theme.line
        clip: true
        Behavior on border.color { ColorAnimation { duration: 400 } }

        // Each lit colour pools in its own part of the tile, so a mixed room reads as mixed.
        Repeater {
            model: tile.colors
            delegate: Glow {
                required property string modelData
                required property int index
                readonly property real spread: tile.colors.length === 1 ? 0.5 : 0.2 + index * 0.6 / (tile.colors.length - 1)
                x: parent.width * spread - width / 2
                y: parent.height * 0.35 - height / 2
                width: parent.width * (tile.colors.length === 1 ? 1.6 : 1.2)
                height: width
                color: modelData
                strength: (0.18 + tile.room.brightness * 0.5) * (tile.colors.length === 1 ? 1 : 0.8)
            }
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: tile.opened()
    }

    // One orb per lit colour (up to three), brightest in front; a single dark orb when all are off.
    Item {
        x: 16
        y: 18
        width: 46
        height: 38

        Orb {
            visible: tile.colors.length <= 1
            color: tile.lit ? tile.colors[0] : Theme.unlit
            lit: tile.lit
            brightness: tile.room.brightness
        }
        Repeater {
            readonly property var spots: tile.colors.length === 2 ? [[0, 7], [18, 7]] : [[0, 14], [11, 0], [22, 14]]
            id: cluster
            model: tile.colors.length > 1 ? tile.colors : []
            delegate: Orb {
                required property string modelData
                required property int index
                // While the colours change from three to two, the third orb outlives its spot.
                readonly property var spot: cluster.spots[index] || [0, 0]
                x: spot[0]
                y: spot[1]
                z: -index
                width: 24
                height: 24
                color: modelData
                brightness: tile.room.brightness * 0.6
            }
        }
    }

    GlowSwitch {
        anchors.top: parent.top
        anchors.topMargin: 18
        anchors.right: parent.right
        anchors.rightMargin: 14
        checked: tile.room.anyTargetOn
        pending: tile.room.pendingCount > 0
        enabled: tile.reachable
        onClicked: App.manager.setGroupPower(tile.room.groupId, !tile.room.anyTargetOn)
        Accessible.name: "Power every light in " + tile.room.name
    }

    Column {
        anchors.left: parent.left
        anchors.right: expander.left
        anchors.bottom: parent.bottom
        anchors.margins: 16
        anchors.rightMargin: 8
        spacing: 2

        Text {
            width: parent.width
            elide: Text.ElideRight
            text: tile.room.name
            color: tile.lit ? Theme.text : Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeBody
            font.weight: Font.DemiBold
        }
        Text {
            width: parent.width
            elide: Text.ElideRight
            text: App.describeRoom(tile.room)
            color: tile.room.notRespondingCount ? Theme.crit : Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeMeta
            font.features: { "tnum": 1 }
        }
    }

    // Expand / collapse: shows the room's lights in a band below this row.
    Rectangle {
        id: expander
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        width: 32
        height: 32
        radius: 16
        color: tile.expanded ? Theme.accentWash : expandArea.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(1, 1, 1, 0.04)
        border.color: tile.expanded ? Qt.rgba(1, 0.706, 0.412, 0.4) : Theme.line

        Icon {
            anchors.centerIn: parent
            size: 18
            path: "M6 9l6 6 6-6"
            color: tile.expanded ? Theme.accent : Theme.muted
            rotation: tile.expanded ? 180 : 0
            Behavior on rotation { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }
        }
        MouseArea {
            id: expandArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: tile.toggled()
        }
        Accessible.role: Accessible.Button
        Accessible.name: (tile.expanded ? "Hide the lights in " : "Show the lights in ") + tile.room.name
    }

    DropTarget {
        host: tile.dragHost
        serials: tile.serials
        name: tile.room.name
    }

    // Keyboard: Enter/Space opens the room's controls, E expands it.
    activeFocusOnTab: true
    Keys.onReturnPressed: opened()
    Keys.onSpacePressed: opened()
    Keys.onPressed: e => { if (e.key === Qt.Key_E) { toggled(); e.accepted = true } }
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
