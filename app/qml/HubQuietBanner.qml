import QtQuick
import QtQuick.Layouts
import LumenApp

// Lumen Hub is on the bus but has stopped vouching for its lights (their liveliness lapsed: it
// stopped, hung, or lost the network). The lights show what it last reported until it's back.
Rectangle {
    readonly property bool quiet: App.hub.connected && !App.hub.lightsCurrent

    visible: quiet
    implicitHeight: visible ? row.implicitHeight + 28 : 0
    radius: Theme.radiusMd
    color: Theme.alpha(Theme.warn, 0.1)
    border.color: Theme.alpha(Theme.warn, 0.45)

    RowLayout {
        id: row
        x: 16
        width: parent.width - 32
        anchors.verticalCenter: parent.verticalCenter
        spacing: 12
        Rectangle {
            width: 8; height: 8; radius: 4
            color: Theme.warn
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Lumen Hub has gone quiet. The lights show what it last reported, and changes wait until it's back."
            color: Theme.text
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }
    }
}
