import QtQuick
import QtQuick.Controls
import LumenApp

// Small outlined pill with an optional colour swatch, for presets and filters.
AbstractButton {
    id: control

    property color swatch: "transparent"
    property bool selected: false

    implicitHeight: 28
    implicitWidth: row.implicitWidth + 24
    focusPolicy: Qt.StrongFocus

    background: Rectangle {
        radius: height / 2
        color: control.selected ? Theme.text : control.down ? Theme.line : "transparent"
        border.color: control.selected ? Theme.text : control.hovered ? Theme.lineHover : Theme.lineStrong
        FocusRing { target: control; radius: height / 2 }
    }

    contentItem: Item {
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 6

            Rectangle {
                visible: control.swatch.a > 0
                anchors.verticalCenter: parent.verticalCenter
                width: 10
                height: 10
                radius: 5
                color: control.swatch
            }
            Text {
                text: control.text
                color: control.selected ? Theme.ink : Theme.text
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeMeta
            }
        }
    }
}
