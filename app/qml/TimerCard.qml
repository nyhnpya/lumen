import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// One of the home's timers on Home: its label, the time left (counting down), and pause or
// resume, a minute more, and cancel. The hub keeps it; any screen's changes show on every screen.
Rectangle {
    id: card

    required property var timer   // an entry of App.hub.timers
    property real now: Date.now()

    readonly property string state_: timer.state
    readonly property real remaining: state_ === "running" ? timer.endsAt - now
                                 : state_ === "paused" ? timer.remainingMs : 0
    readonly property string name: timer.label !== "" ? timer.label : "Timer"

    implicitWidth: 236
    implicitHeight: column.implicitHeight + 32
    radius: Theme.radiusLg
    color: Theme.alpha(Theme.surface, 0.85)
    border.color: state_ === "ringing" ? Theme.accent : Theme.line

    // Counting: a few times a second while it runs, so the seconds turn on time.
    Timer {
        running: card.state_ === "running"
        repeat: true
        interval: 250
        triggeredOnStart: true
        onTriggered: card.now = Date.now()
    }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: 16
        spacing: 6

        Text {
            Layout.fillWidth: true
            text: card.name.toUpperCase()
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeEyebrow
            font.letterSpacing: 1.4
            elide: Text.ElideRight
        }
        Text {
            text: card.state_ === "ringing" ? "Done" : Clock.countdown(card.remaining)
            color: card.state_ === "paused" ? Theme.muted : card.state_ === "ringing" ? Theme.accent : Theme.text
            font.family: Theme.fontDisplay
            font.pixelSize: 40
            font.weight: Font.DemiBold
            font.letterSpacing: -0.6
            font.features: { "tnum": 1 }
        }
        Text {
            Layout.fillWidth: true
            text: (card.state_ === "paused" ? "Paused · " : "") + Clock.length(card.timer.durationMs) + " timer"
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
            elide: Text.ElideRight
        }
        RowLayout {
            Layout.topMargin: 6
            spacing: 8
            LumenButton {
                visible: card.state_ !== "ringing"
                implicitHeight: 40
                text: card.state_ === "paused" ? "Resume" : "Pause"
                onClicked: card.state_ === "paused" ? App.hub.resumeTimer(card.timer.id)
                                                    : App.hub.pauseTimer(card.timer.id)
                Accessible.name: text + " " + card.name
            }
            LumenButton {
                implicitHeight: 40
                text: "+1 min"
                onClicked: App.hub.addToTimer(card.timer.id, 60000)
                Accessible.name: "One more minute on " + card.name
            }
            Item { Layout.fillWidth: true }
            LumenButton {
                kind: "ghost"
                implicitHeight: 40
                text: "✕"
                onClicked: card.state_ === "ringing" ? App.hub.dismissTimer(card.timer.id)
                                                     : App.hub.cancelTimer(card.timer.id)
                Accessible.name: "Cancel " + card.name
            }
        }
    }
}
