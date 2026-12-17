import QtQuick
import QtQuick.Layouts
import LumenApp

// Lumen Hub speaks a different major version of the data model than this Lumen Home: records may
// not mean the same to both, so one of the two needs updating.
Rectangle {
    readonly property bool mismatch: App.hub.connected && !App.hub.modelCompatible

    visible: mismatch
    implicitHeight: visible ? row.implicitHeight + 28 : 0
    radius: Theme.radiusMd
    color: Theme.alpha(Theme.crit, 0.1)
    border.color: Theme.alpha(Theme.crit, 0.45)

    RowLayout {
        id: row
        x: 16
        width: parent.width - 32
        anchors.verticalCenter: parent.verticalCenter
        spacing: 12
        Rectangle {
            width: 8; height: 8; radius: 4
            color: Theme.crit
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "This hub speaks Lumen data model " + App.hub.modelMajor + "." + App.hub.modelMinor
                  + "; this Lumen Home speaks " + App.hub.appModel + ". Update Lumen Home (or the hub) so they match."
            color: Theme.text
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }
    }
}
