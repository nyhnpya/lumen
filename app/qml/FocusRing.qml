import QtQuick
import LumenApp

// Keyboard focus outline in the accent colour, drawn just outside `target`.
Rectangle {
    property Item target: parent

    anchors.fill: parent
    anchors.margins: -3
    radius: Theme.radiusSm
    color: "transparent"
    border.color: Theme.accent
    border.width: 2
    visible: target && target.visualFocus
}
