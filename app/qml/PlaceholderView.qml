import QtQuick
import LumenApp

// Stand-in for a section that a later build step fills in.
Item {
    property string title
    property string detail

    Column {
        anchors.centerIn: parent
        width: Math.min(parent.width - 64, 480)
        spacing: 8
        Text {
            text: parent.parent.title
            color: Theme.text
            font.family: Theme.fontDisplay
            font.pixelSize: 36
            font.weight: Font.DemiBold
        }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            text: parent.parent.detail
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeBody
        }
    }
}
