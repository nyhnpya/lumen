import QtQuick
import QtQuick.Controls
import LumenApp

// Interim Workbench: every device with its LAN details, until step 4's table, inspector and packet log.
ListView {
    id: list

    property bool narrow: false
    property string highlightSerial

    leftMargin: Math.max(narrow ? Theme.gutterNarrow : Theme.gutter, (width - 900) / 2)
    rightMargin: leftMargin
    topMargin: 28
    bottomMargin: narrow ? 110 : 32
    spacing: 8
    clip: true
    model: App.devices
    currentIndex: -1
    ScrollBar.vertical: ScrollBar {}

    header: Item {
        width: list.width - list.leftMargin - list.rightMargin
        height: 96
        Column {
            spacing: 4
            Text {
                text: "LAN · " + App.devices.count + (App.devices.count === 1 ? " DEVICE" : " DEVICES") + " ANSWERED"
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeEyebrow
                font.letterSpacing: 1.4
            }
            Text {
                text: "Workbench"
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: list.narrow ? 32 : Theme.sizeH1
                font.weight: Font.DemiBold
            }
        }
    }

    section.property: "group"
    section.delegate: Item {
        required property string section
        width: list.width - list.leftMargin - list.rightMargin
        height: 44
        Text {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 6
            text: parent.section
            color: Theme.text
            font.family: Theme.fontDisplay
            font.pixelSize: Theme.sizeH2
            font.weight: Font.DemiBold
        }
    }

    delegate: DeviceRow {
        width: list.width - list.leftMargin - list.rightMargin
        border.color: device.serial === list.highlightSerial ? Theme.accent : Theme.line
        onPowerToggled: on => App.manager.setPower(device.serial, on)
    }

    function show(serial) {
        highlightSerial = serial
        for (let i = 0; i < count; ++i) {
            if (App.devices.data(App.devices.index(i, 0), Qt.UserRole + 4) === serial) {
                positionViewAtIndex(i, ListView.Center)
                return
            }
        }
    }
}
