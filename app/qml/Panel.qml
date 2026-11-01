import QtQuick
import LumenApp

// A raised card for Workbench content. Put children in `content`.
Rectangle {
    default property alias content: inner.data
    property real padding: 18

    implicitHeight: inner.childrenRect.height + 2 * padding
    radius: Theme.radiusLg
    color: Theme.alpha(Theme.surface, 0.92)
    border.color: Theme.line

    Item {
        id: inner
        x: parent.padding
        y: parent.padding
        width: parent.width - 2 * parent.padding
        height: childrenRect.height
    }
}
