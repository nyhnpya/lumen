import QtQuick
import QtQuick.Layouts
import LumenApp

// An expanded room: its lights as bulb tiles, in a band under the room's row. A notch points up at
// the room tile (`notchX`, in the band's coordinates).
Item {
    id: band

    required property var room
    property real notchX: 40
    property bool narrow: false
    property string selectedSerial
    property var dragHost: null
    signal openDevice(var device)

    implicitHeight: content.implicitHeight + 32

    Rectangle {
        id: panel
        anchors.fill: parent
        radius: Theme.radiusLg
        color: "#0e1117"
        border.color: Theme.lineStrong
    }

    // The notch: the top half of a rotated square, its base covering the band's top border.
    Item {
        x: Math.max(Theme.radiusLg, Math.min(band.width - Theme.radiusLg, band.notchX)) - width / 2
        y: -height + 1
        width: 20
        height: 10
        clip: true
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: parent.height - height / 2
            width: 14
            height: 14
            rotation: 45
            color: panel.color
            border.color: Theme.lineStrong
        }
    }

    ColumnLayout {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 16
        spacing: 12

        // What a schedule on Lumen Hub does to the room next.
        RowLayout {
            id: nextRow
            // Re-read each half minute, so a run that has passed gives way to the one after it.
            property real now: Date.now()
            readonly property var next: (App.hub.schedules, App.nextForRoom(band.room, now))
            Timer { interval: 30000; running: true; repeat: true; onTriggered: nextRow.now = Date.now() }

            Layout.fillWidth: true
            visible: next !== null
            spacing: 8
            Icon {
                visible: nextRow.next !== null
                size: 15
                path: "M12 7v5l3 2M21 12a9 9 0 1 1-18 0a9 9 0 0 1 18 0"
                color: Theme.accent
            }
            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: nextRow.next ? "Next: " + (nextRow.next.on ? "on " : "off ") + App.whenWords(nextRow.next.at, nextRow.now)
                                     + " · " + nextRow.next.name
                                   : ""
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
                font.features: { "tnum": 1 }
            }
        }

        Text {
            visible: !band.room.assigned
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "These lights report no room. Open one and use “Open in Workbench” to name it and move it to a room."
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }

        // The Item takes its width from the layout; the Flow's own implicit width (from its tiles)
        // would otherwise feed back into the column count.
        Item {
            Layout.fillWidth: true
            implicitHeight: grid.height

            Flow {
                id: grid
                width: parent.width
                readonly property int gap: 12
                readonly property int columns: band.narrow ? 2 : Math.max(1, Math.floor((width + gap) / (168 + gap)))
                readonly property real cellWidth: (width - (columns - 1) * gap) / columns
                spacing: gap

                Repeater {
                    model: band.room.devices
                    delegate: LightTile {
                        required property var modelData
                        device: modelData
                        selected: modelData.serial === band.selectedSerial
                        dragHost: band.dragHost
                        width: grid.cellWidth
                        height: 156
                        onOpened: band.openDevice(modelData)
                    }
                }
            }
        }
    }
}
