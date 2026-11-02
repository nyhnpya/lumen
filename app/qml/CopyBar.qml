import QtQuick
import QtQuick.Layouts
import LumenApp

// Progress of a drag-and-drop copy, one light at a time ("Copying Kitchen to Hall · 3 of 6
// confirmed · now Light 4", with Stop), then how it went, for a few seconds.
Rectangle {
    id: bar

    readonly property var copier: App.copier
    property string result      // set when a copy ends
    property bool problem: false

    visible: copier.active || resultTimer.running
    height: column.implicitHeight + 24
    radius: Theme.radiusMd
    color: Theme.raised
    border.color: problem && !copier.active ? Qt.rgba(1, 0.42, 0.42, 0.5) : Theme.lineStrong

    Connections {
        target: bar.copier
        function onFinished(done, failed, stopped) {
            const total = bar.copier.total
            bar.problem = failed > 0
            bar.result = (stopped ? "Stopped · " : "") + "Copied " + bar.copier.sourceName + " to "
                    + done + (done === total || stopped ? "" : " of " + total) + (done === 1 ? " light" : " lights")
                    + (failed ? " · didn't confirm: " + bar.copier.failed.join(", ") : "")
            resultTimer.restart()
        }
    }
    Timer { id: resultTimer; interval: bar.problem ? 15000 : 6000 }

    ColumnLayout {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 16
        anchors.rightMargin: 12
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Text {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: bar.copier.active
                      ? "Copying " + bar.copier.sourceName + " to " + bar.copier.targetName + " · "
                        + bar.copier.done + " of " + bar.copier.total + " confirmed"
                        + (bar.copier.current ? " · now " + bar.copier.current : "")
                      : bar.result
                color: !bar.copier.active && bar.problem ? Theme.crit : Theme.text
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
                font.features: { "tnum": 1 }
            }
            LumenButton {
                kind: "ghost"
                text: bar.copier.active ? "Stop" : "Close"
                onClicked: bar.copier.active ? bar.copier.stop() : resultTimer.stop()
            }
        }

        // One segment per light: confirmed, failed, in progress, or still to go.
        Row {
            visible: bar.copier.active
            Layout.fillWidth: true
            spacing: 3
            Repeater {
                model: bar.copier.total
                delegate: Rectangle {
                    required property int index
                    readonly property int finishedCount: bar.copier.done + bar.copier.failed.length
                    width: (column.width - (bar.copier.total - 1) * 3) / bar.copier.total
                    height: 4
                    radius: 2
                    color: index < bar.copier.done ? Theme.accent
                         : index < finishedCount ? Theme.crit
                         : index === finishedCount ? Qt.rgba(1, 0.706, 0.412, 0.45)
                         : Qt.rgba(1, 1, 1, 0.08)
                }
            }
        }
    }
}
