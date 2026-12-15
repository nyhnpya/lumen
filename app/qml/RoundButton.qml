import QtQuick
import QtQuick.Controls
import LumenApp

// A round button with an icon or a character; `lit` glows amber (power on), `warn` red (muted).
AbstractButton {
    id: round

    property real size: 40
    property bool lit: false
    property bool warn: false
    property string iconPath: ""
    property string label: ""
    property string accessibleName: ""

    implicitWidth: size
    implicitHeight: size
    focusPolicy: Qt.StrongFocus
    Accessible.name: accessibleName
    ToolTip.visible: hovered && accessibleName !== ""
    ToolTip.text: accessibleName
    ToolTip.delay: 600
    opacity: enabled ? 1 : 0.45

    readonly property color ink: lit ? Theme.accent : warn ? Theme.crit : Theme.text

    background: Rectangle {
        radius: width / 2
        color: round.lit ? Theme.accentWash : round.down ? Theme.line : Theme.raised
        border.color: round.lit ? Theme.accent : round.warn ? Theme.crit : round.hovered ? Theme.lineHover : Theme.lineStrong
        FocusRing { target: round; radius: width / 2 }
    }
    contentItem: Item {
        Icon {
            visible: round.iconPath !== ""
            anchors.centerIn: parent
            path: round.iconPath
            color: round.ink
            size: round.size > 44 ? 24 : 18
        }
        Text {
            visible: round.label !== ""
            anchors.centerIn: parent
            text: round.label
            color: round.ink
            font.family: Theme.fontBody
            font.pixelSize: 20
        }
    }
}
