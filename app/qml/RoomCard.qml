import QtQuick
import QtQuick.Controls
import LumenApp

// A room on Lights: a card glowing in the colours of its lights that are on (dark when they're all off),
// its name and state, an On/Off button for the whole room, and an arrow that shows the room's lights under its row.
// Tapping the card opens the room's brightness and colour; dragging it copies its look onto another room or light.
Item {
    id: card

    required property var room
    property bool expanded: false
    property var dragHost: null   // Lights: drag this room onto lights or rooms to copy its look
    readonly property var colors: room.litColors.slice(0, 3)
    readonly property bool lit: colors.length > 0
    readonly property bool reachable: room.count > room.offlineCount
    readonly property var serials: room.devices.map(d => d.serial)
    signal toggled()
    signal adjust()
    // One tap opens or closes the room; a second within 0.4 s is the same tap arriving twice, not a change of mind.
    property double lastToggle: 0
    function toggle() {
        const now = Date.now()
        if (now - lastToggle > 400)
            toggled()
        lastToggle = now
    }

    // A room with no light answering has nothing to adjust: the tap shows its lights instead.
    function open() {
        if (reachable)
            adjust()
        else
            toggle()
    }

    implicitWidth: 220
    implicitHeight: 92
    opacity: !reachable ? 0.55 : dragger.busy ? 0.5 : 1

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusMd
        color: Theme.surface
        border.color: card.expanded ? Theme.accent : area.containsMouse ? Theme.lineStrong : Theme.line
        clip: true
        Behavior on border.color { ColorAnimation { duration: 300 } }

        // Up to three of the room's lit colours, pooled along the card; none when it's dark.
        Repeater {
            model: card.colors
            delegate: Glow {
                required property string modelData
                required property int index
                width: 150
                height: 150
                x: 10 + index * 60 - 40
                y: -50
                color: modelData
                strength: 0.25 + card.room.brightness * 0.3
            }
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        pressAndHoldInterval: 500
        onClicked: card.open()
    }

    // Dragged, the room gives the look of its brightest light that's on.
    LookDrag {
        id: dragger
        host: card.dragHost
        tileArea: area
        onTapped: card.open()
        allowed: card.reachable
        what: () => ({ name: card.room.name, serials: card.serials,
                       color: card.lit ? card.colors[0] : Theme.unlit, lit: card.lit })
    }

    Column {
        anchors.left: parent.left
        anchors.right: expander.left
        anchors.bottom: parent.bottom
        anchors.margins: 14
        anchors.rightMargin: 10
        spacing: 2
        Text {
            width: parent.width
            elide: Text.ElideRight
            text: card.room.name
            color: card.lit ? Theme.text : Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeBody
            font.weight: Font.DemiBold
        }
        Text {
            width: parent.width
            elide: Text.ElideRight
            text: App.describeRoom(card.room)
            color: card.room.notRespondingCount ? Theme.crit : Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeMeta
            font.features: { "tnum": 1 }
        }
    }

    // Shows or hides the room's lights under its row.
    Rectangle {
        id: expander
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: power.left
        anchors.rightMargin: 8
        width: 36
        height: 36
        radius: 18
        color: card.expanded ? Theme.accentWash : expandArea.pressed ? Theme.line : Qt.rgba(0, 0, 0, 0.25)
        border.color: card.expanded ? Qt.rgba(1, 0.706, 0.412, 0.4) : Theme.lineStrong

        Icon {
            anchors.centerIn: parent
            size: 18
            path: "M6 9l6 6 6-6"
            color: card.expanded ? Theme.accent : Theme.text
            rotation: card.expanded ? 180 : 0
            Behavior on rotation { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }
        }
        MouseArea {
            id: expandArea
            anchors.fill: parent
            anchors.margins: -6
            cursorShape: Qt.PointingHandCursor
            onClicked: card.toggle()
        }
        Accessible.role: Accessible.Button
        Accessible.name: (card.expanded ? "Hide the lights in " : "Show the lights in ") + card.room.name
    }

    PowerButton {
        id: power
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: 12
        on: card.room.anyTargetOn
        pending: card.room.pendingCount > 0
        name: card.room.name
        enabled: card.reachable
        onPressed: App.manager.setGroupPower(card.room.groupId, !card.room.anyTargetOn)
    }

    DropTarget {
        host: card.dragHost
        serials: card.serials
        name: card.room.name
    }

    // Keyboard: Enter adjusts the room, E shows its lights, Space switches it.
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: "Brightness and colour for " + card.room.name
    Keys.onReturnPressed: open()
    Keys.onSpacePressed: if (reachable) App.manager.setGroupPower(room.groupId, !room.anyTargetOn)
    Keys.onPressed: e => { if (e.key === Qt.Key_E) { toggle(); e.accepted = true } }
    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        radius: Theme.radiusMd + 3
        color: "transparent"
        border.color: Theme.accent
        border.width: 2
        visible: card.activeFocus
    }
}
