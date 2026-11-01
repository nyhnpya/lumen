import QtQuick
import QtQuick.Controls
import LumenApp

// Pill button. `kind`: "normal", "primary" (amber), "ghost" (no fill) or "danger" (red text).
Button {
    id: control

    property string kind: "normal"

    implicitHeight: 34
    leftPadding: 16
    rightPadding: 16
    font.family: Theme.fontBody
    font.pixelSize: Theme.sizeSmall
    font.weight: Font.Medium
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : 0.4

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.kind === "primary" ? Theme.accentInk : control.kind === "danger" ? Theme.crit : Theme.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: height / 2
        color: control.kind === "primary" ? (control.hovered ? Qt.lighter(Theme.accent, 1.08) : Theme.accent)
             : control.kind === "ghost" ? (control.down ? Theme.line : "transparent")
             : (control.down ? Theme.surface : Theme.raised)
        border.color: control.kind === "primary" ? Theme.accent : control.hovered ? Theme.lineHover : Theme.lineStrong
        FocusRing { target: control; radius: height / 2 }
    }
}
