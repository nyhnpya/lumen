import QtQuick
import QtQuick.Controls
import LumenApp

// Single-line pill text field.
TextField {
    id: control

    implicitHeight: 34
    leftPadding: 14
    rightPadding: 14
    color: Theme.text
    placeholderTextColor: Theme.faint
    selectionColor: Theme.alpha(Theme.accent, 0.4)
    font.family: Theme.fontBody
    font.pixelSize: Theme.sizeSmall

    TouchSelection {}

    background: Rectangle {
        radius: height / 2
        color: Theme.raised
        border.color: control.activeFocus ? Theme.accent : Theme.lineStrong
    }
}
