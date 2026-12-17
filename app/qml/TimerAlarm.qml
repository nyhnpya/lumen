import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// A timer gone off: over everything, popups included, on every screen at once, until someone
// stops it (on any screen) or the hub stops it after ten minutes. Several at once show one at a
// time, the longest ringing first. Main puts it above the overlay.
Item {
    id: alarm

    readonly property var ringing: (App.hub.timers || []).filter(t => t.state === "ringing")
    readonly property var timer: ringing.length > 0 ? ringing[0] : null
    readonly property string name: timer && timer.label !== "" ? timer.label : "Timer"
    property real now: Date.now()

    visible: timer !== null

    Timer {
        running: alarm.visible
        repeat: true
        interval: 1000
        triggeredOnStart: true
        onTriggered: alarm.now = Date.now()
    }

    // Takes every touch, so nothing underneath is pressed by mistake.
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        onWheel: (wheel) => wheel.accepted = true
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0.02, 0.02, 0.04, 0.88)
    }

    // A slow amber pulse, so it's seen from across the room.
    Rectangle {
        id: pulse
        anchors.centerIn: parent
        width: Math.max(parent.width, parent.height) * 1.4
        height: width
        radius: width / 2
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.alpha(Theme.accent, 0.35) }
            GradientStop { position: 0.6; color: Theme.alpha(Theme.accent, 0.0) }
        }
        SequentialAnimation on opacity {
            running: alarm.visible
            loops: Animation.Infinite
            NumberAnimation { from: 0.25; to: 1.0; duration: 900; easing.type: Easing.InOutSine }
            NumberAnimation { from: 1.0; to: 0.25; duration: 900; easing.type: Easing.InOutSine }
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 560)
        spacing: 18

        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: "TIMER DONE" + (alarm.ringing.length > 1 ? " · " + alarm.ringing.length + " RINGING" : "")
            color: Theme.accent
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeEyebrow
            font.letterSpacing: 2
        }
        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: alarm.name
            color: Theme.text
            font.family: Theme.fontDisplay
            font.pixelSize: alarm.height < 600 ? 44 : 64
            font.weight: Font.DemiBold
            font.letterSpacing: -1
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: alarm.timer ? Clock.length(alarm.timer.durationMs) + " timer · went off "
                                + Clock.countdown(Math.max(0, alarm.now - alarm.timer.rangAt)) + " ago" : ""
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeBody
        }
        LumenButton {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 8
            Layout.preferredWidth: Math.min(alarm.width - 48, 320)
            implicitHeight: 64
            kind: "primary"
            text: "Stop"
            font.pixelSize: 20
            onClicked: App.hub.dismissTimer(alarm.timer.id)
            Accessible.name: "Stop " + alarm.name
        }
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 10
            LumenButton {
                implicitHeight: 48
                text: "+1 min"
                onClicked: App.hub.addToTimer(alarm.timer.id, 60000)
            }
            LumenButton {
                implicitHeight: 48
                text: "+5 min"
                onClicked: App.hub.addToTimer(alarm.timer.id, 300000)
            }
        }
    }
}
