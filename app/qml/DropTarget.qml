import QtQuick
import LumenApp

// Lets a tile take a dragged light or room: when something else is dragged over it, the tile lights
// up with "Copy here", and dropping copies the dragged look onto `serials`. `host` is Home, which
// owns the drag; with no host the tile isn't a target.
DropArea {
    id: target

    property var host: null
    property var serials: []
    property string name

    anchors.fill: parent
    keys: ["lumen/look"]
    enabled: host !== null
    readonly property bool armed: containsDrag && host !== null && host.canDrop(serials)
    onDropped: if (armed) host.dropOn(serials, name)

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusLg
        color: Qt.rgba(1, 0.706, 0.412, 0.1)
        border.color: Theme.accent
        border.width: 2
        visible: target.armed

        Rectangle {
            anchors.centerIn: parent
            width: label.implicitWidth + 24
            height: 30
            radius: 15
            color: Theme.accent
            Text {
                id: label
                anchors.centerIn: parent
                text: target.serials.length > 1 ? "Copy to " + target.serials.length + " lights" : "Copy here"
                color: Theme.accentInk
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
                font.weight: Font.DemiBold
            }
        }
    }
}
