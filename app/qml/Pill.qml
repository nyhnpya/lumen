import QtQuick
import LumenApp

// Small status label with a leading dot, in one colour (ok, warn, crit, info or muted).
Rectangle {
    id: pill

    property string text
    property color tone: Theme.muted

    implicitWidth: row.implicitWidth + 20
    implicitHeight: 22
    radius: height / 2
    color: "transparent"
    border.color: tone

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 6
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 6; height: 6; radius: 3
            color: pill.tone
        }
        Text {
            text: pill.text
            color: pill.tone
            font.family: Theme.fontBody
            font.pixelSize: 11
            font.letterSpacing: 0.4
        }
    }
}
