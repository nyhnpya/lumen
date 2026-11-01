import QtQuick
import QtQuick.Controls
import LumenApp

// Power switch in the amber accent, matching the mockup's tile switch.
// Holds no state of its own: bind `checked` to the device and act on `clicked`. While `pending`,
// it shows the requested position faded until the device confirms it.
Switch {
    id: control

    property bool pending: false

    checkable: false
    implicitWidth: 44
    implicitHeight: 26
    padding: 0
    opacity: !enabled ? 0.4 : pending ? 0.55 : 1
    Behavior on opacity { NumberAnimation { duration: 200 } }

    indicator: Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: control.checked ? Qt.rgba(1, 0.706, 0.412, 0.25) : Qt.rgba(1, 1, 1, 0.06)
        border.color: control.checked ? Qt.rgba(1, 0.706, 0.412, 0.5) : Theme.lineStrong
        Behavior on color { ColorAnimation { duration: 200 } }

        Rectangle {
            x: control.checked ? parent.width - width - 4 : 4
            anchors.verticalCenter: parent.verticalCenter
            width: 18
            height: 18
            radius: 9
            color: control.checked ? Theme.accent : Theme.muted
            Behavior on x { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }
            Behavior on color { ColorAnimation { duration: 200 } }
        }
    }

    contentItem: Item {}

    focusPolicy: Qt.StrongFocus
    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        radius: height / 2
        color: "transparent"
        border.color: Theme.accent
        border.width: 2
        visible: control.visualFocus
    }
}
