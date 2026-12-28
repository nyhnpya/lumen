import QtQuick
import QtQuick.Layouts
import LumenApp

// Lumen has joined but the home hasn't come from Lumen Hub yet: at start-up, after a new hub setting, or back
// from the background. After Settings › Hub › "Say the hub hasn't answered after", it says so, and where
// Lumen is looking.
Rectangle {
    readonly property bool loading: App.hub.loading
    readonly property bool slow: App.hub.loadingSlow

    visible: loading
    implicitHeight: visible ? row.implicitHeight + 28 : 0
    radius: Theme.radiusMd
    color: slow ? Theme.alpha(Theme.warn, 0.1) : Theme.accentWash
    border.color: slow ? Theme.alpha(Theme.warn, 0.45) : Theme.alpha(Theme.accent, 0.35)

    RowLayout {
        id: row
        x: 16
        width: parent.width - 32
        anchors.verticalCenter: parent.verticalCenter
        spacing: 12
        Rectangle {
            id: dot
            width: 8; height: 8; radius: 4
            color: slow ? Theme.warn : Theme.accent
            SequentialAnimation on opacity {
                running: loading && !slow
                loops: Animation.Infinite
                NumberAnimation { to: 0.25; duration: 700; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 700; easing.type: Easing.InOutSine }
                onStopped: dot.opacity = 1
            }
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: !slow ? "Loading your home…"
                  : "Still loading your home. Lumen Hub hasn't answered yet, and Lumen keeps trying. "
                    + (App.hub.relayError !== "" ? "The relay in Settings can't be used: " + App.hub.relayError
                       : App.hub.viaRelay ? "It's looking through the relay at " + App.hub.relay + "."
                       : App.hub.address ? "It's looking for the hub at " + App.hub.address
                                           + ". Away from home? Add the relay in Settings."
                       : "Away from home? Add the relay in Settings.")
            color: Theme.text
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }
    }
}
