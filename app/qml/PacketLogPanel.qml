import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Live LAN traffic: sent (blue), received (green), retries (amber), failures (red), other apps'
// replies (grey). Narrowed to the selected light unless "This light only" is turned off.
Panel {
    id: panel

    property var device: null
    property bool thisLightOnly: true

    Binding {
        target: App.packetLog
        property: "serialFilter"
        value: panel.thisLightOnly && panel.device ? panel.device.serial : ""
    }

    ColumnLayout {
        width: parent.width
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Text {
                Layout.fillWidth: true
                text: "PACKET LOG"
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeEyebrow
                font.weight: Font.Medium
                font.letterSpacing: 1.4
            }
            Chip {
                text: "This light only"
                selected: panel.thisLightOnly
                onClicked: panel.thisLightOnly = !panel.thisLightOnly
            }
            LumenButton {
                kind: "ghost"
                text: App.packetLog.paused ? "Resume" : "Pause"
                onClicked: App.packetLog.paused = !App.packetLog.paused
            }
            CopyButton { provide: () => App.packetLog.text() }
            LumenButton { kind: "ghost"; text: "Clear"; onClicked: App.packetLog.clear() }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 300
            radius: Theme.radiusMd
            color: "#07080c"
            border.color: Theme.line

            ListView {
                id: lines
                anchors.fill: parent
                anchors.margins: 10
                clip: true
                model: App.packetLog
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                ScrollBar.horizontal: ScrollBar {}
                contentWidth: App.packetLog.serialFilter ? 560 : 720
                flickableDirection: Flickable.AutoFlickIfNeeded

                // Follow new lines unless the user has scrolled up to read.
                property bool following: true
                onMovementEnded: following = atYEnd
                onCountChanged: if (following) Qt.callLater(positionViewAtEnd)

                delegate: Text {
                    required property var model
                    text: model.text
                    // PacketLog::Kind: Sent, Retry, Received, Other, Failed
                    color: [Theme.info, Theme.warn, Theme.ok, Theme.faint, Theme.crit][model.kind]
                    font.family: Theme.fontMono
                    font.pixelSize: 11
                    lineHeight: 1.5
                }

                Text {
                    anchors.centerIn: parent
                    visible: lines.count === 0
                    text: App.packetLog.paused ? "Paused" : "Waiting for traffic…"
                    color: Theme.faint
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            LumenCombo {
                id: message
                Layout.fillWidth: true
                model: App.manager.rawMessages()
                textRole: "name"
                valueRole: "type"
                Accessible.name: "Message to send"
            }
            LumenButton {
                kind: "primary"
                text: "Send to " + (panel.device ? (panel.device.label || panel.device.serial) : "…")
                enabled: !!panel.device
                onClicked: App.manager.sendRaw(panel.device.serial, message.currentValue)
            }
        }
    }
}
