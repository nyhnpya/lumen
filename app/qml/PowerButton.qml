import QtQuick
import LumenApp

// One button that says what the room is, On (amber) or Off, and switches it when pressed.
Rectangle {
    id: button

    property bool on: false
    property bool pending: false        // asked for, not yet confirmed by the lights
    property string name                // for the screen reader: "Turn on <name>"
    signal pressed()

    // A second press within 0.4 s is the same press arriving twice, and would switch the room straight back.
    property double lastPress: 0

    implicitWidth: 64
    implicitHeight: 36
    radius: height / 2
    color: on ? Theme.accent : tap.pressed ? Theme.line : Qt.rgba(0, 0, 0, 0.25)
    border.color: on ? Theme.accent : Theme.lineStrong
    opacity: !enabled ? 0.5 : pending ? 0.6 : 1
    Behavior on color { ColorAnimation { duration: 200 } }

    Text {
        anchors.centerIn: parent
        text: button.on ? "On" : "Off"
        color: button.on ? Theme.accentInk : Theme.text
        font.family: Theme.fontBody
        font.pixelSize: Theme.sizeSmall
        font.weight: Font.DemiBold
    }

    MouseArea {
        id: tap
        anchors.fill: parent
        anchors.margins: -6
        cursorShape: Qt.PointingHandCursor
        onClicked: {
            const now = Date.now()
            if (now - button.lastPress > 400)
                button.pressed()
            button.lastPress = now
        }
    }

    Accessible.role: Accessible.Button
    Accessible.name: (on ? "Turn off " : "Turn on ") + name
}
