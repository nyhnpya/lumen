import QtQuick
import QtQuick.Layouts
import LumenApp

// "What's on now": one card per room with lights on, glowing in that room's colours, with a quick
// off. Tapping a card jumps to the room.
ColumnLayout {
    id: strip

    signal jumpTo(var room)

    spacing: 12

    RowLayout {
        Layout.fillWidth: true

        Text {
            text: "WHAT'S ON NOW"
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeEyebrow
            font.weight: Font.Medium
            font.letterSpacing: 1.4
        }
        Item { Layout.fillWidth: true }
        LumenButton {
            kind: "ghost"
            text: "Everything off"
            visible: App.rooms.onCount > 0
            onClicked: App.manager.setAllPower(false)
        }
    }

    Text {
        visible: App.rooms.onCount === 0
        text: App.rooms.deviceCount === 0 ? "Looking for lights on your network…" : "Everything is off."
        color: Theme.faint
        font.family: Theme.fontBody
        font.pixelSize: Theme.sizeSmall
    }

    Flow {
        Layout.fillWidth: true
        spacing: 12

        Repeater {
            model: App.rooms
            delegate: Item {
                id: card
                required property var room
                visible: room.onCount > 0
                width: visible ? 220 : 0
                height: visible ? 92 : 0

                Rectangle {
                    anchors.fill: parent
                    radius: Theme.radiusMd
                    color: Theme.surface
                    border.color: hover.containsMouse ? Theme.lineStrong : Theme.line
                    clip: true

                    // Up to three of the room's lit colours, pooled along the card.
                    Repeater {
                        model: card.room.litColors.slice(0, 3)
                        delegate: Glow {
                            required property string modelData
                            required property int index
                            width: 150
                            height: 150
                            x: 10 + index * 60 - 40
                            y: -50
                            color: modelData
                            strength: 0.45
                        }
                    }
                }

                MouseArea {
                    id: hover
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: strip.jumpTo(card.room)
                }

                Column {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.margins: 14
                    anchors.right: offButton.left
                    spacing: 2
                    Text {
                        width: parent.width
                        elide: Text.ElideRight
                        text: card.room.name
                        color: Theme.text
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeBody
                        font.weight: Font.DemiBold
                    }
                    Text {
                        text: card.room.onCount + " of " + card.room.count + " on · " + Math.round(card.room.brightness * 100) + "%"
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeMeta
                        font.features: { "tnum": 1 }
                    }
                }

                LumenButton {
                    id: offButton
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 12
                    implicitHeight: 28
                    leftPadding: 12
                    rightPadding: 12
                    text: "Off"
                    enabled: card.room.anyTargetOn
                    onClicked: App.manager.setGroupPower(card.room.groupId, false)
                    Accessible.name: "Turn off " + card.room.name
                }
            }
        }
    }
}
