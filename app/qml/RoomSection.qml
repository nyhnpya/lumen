import QtQuick
import QtQuick.Layouts
import LumenApp

// A room on Home: its name and totals, whole-room brightness and power, and a grid of bulb tiles.
ColumnLayout {
    id: section

    required property var room
    property bool narrow: false
    property string selectedSerial
    signal openDevice(var device)
    signal openGroup(string title, var lights)

    spacing: 14

    RowLayout {
        Layout.fillWidth: true
        spacing: 16

        Text {
            text: section.room.name
            color: Theme.text
            font.family: Theme.fontDisplay
            font.pixelSize: Theme.sizeH2
            font.weight: Font.DemiBold
            font.letterSpacing: -0.2
        }
        Text {
            text: section.room.onCount + " of " + section.room.count + " on"
                  + (section.room.offlineCount ? " · " + section.room.offlineCount + " not responding" : "")
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
            font.features: { "tnum": 1 }
        }
        Item { Layout.fillWidth: true }

        Text {
            visible: !section.narrow
            text: "Brightness"
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeMeta
        }
        LumenSlider {
            Layout.preferredWidth: section.narrow ? 100 : 140
            from: 0.01
            to: 1
            target: section.room.brightness
            enabled: section.room.count > section.room.offlineCount
            onPreview: v => App.manager.setGroupBrightness(section.room.groupId, v, true)
            onCommit: v => App.manager.setGroupBrightness(section.room.groupId, v, false)
            Accessible.name: section.room.name + " brightness"
        }
        LumenButton {
            kind: "ghost"
            text: "Adjust"
            enabled: section.room.count > section.room.offlineCount
            onClicked: section.openGroup(section.room.name, section.room.devices)
            Accessible.name: "Adjust every light in " + section.room.name
        }
        LumenButton {
            kind: "ghost"
            text: section.room.anyTargetOn ? "All off" : "All on"
            enabled: section.room.count > section.room.offlineCount
            onClicked: App.manager.setGroupPower(section.room.groupId, !section.room.anyTargetOn)
        }
    }

    // As many 168px+ columns as fit the width (two on narrow screens), like CSS auto-fill: a room
    // with few lights leaves empty columns rather than stretching its tiles.
    Text {
        visible: !section.room.assigned
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: "These lights report no room. Open one and use “Open in Workbench” to name it and move it to a room."
        color: Theme.muted
        font.family: Theme.fontBody
        font.pixelSize: Theme.sizeSmall
    }

    // The Item takes its width from the layout; the Flow's own implicit width (from its tiles) would
    // otherwise feed back into the column count.
    Item {
        Layout.fillWidth: true
        implicitHeight: grid.height

        Flow {
            id: grid
            width: parent.width
            readonly property int gap: 12
            readonly property int columns: section.narrow ? 2 : Math.max(1, Math.floor((width + gap) / (168 + gap)))
            readonly property real cellWidth: (width - (columns - 1) * gap) / columns
            spacing: gap

            Repeater {
                model: section.room.devices
                delegate: LightTile {
                    required property var modelData
                    device: modelData
                    selected: modelData.serial === section.selectedSerial
                    width: grid.cellWidth
                    height: 156
                    onOpened: section.openDevice(modelData)
                }
            }
        }
    }
}
