import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Computers: the ones running Lumen Agent, as Lumen Hub knows them. Each reports what it is and
// what it draws; one that stops reporting is kept, marked missing, until it's forgotten.
Flickable {
    id: view

    property bool narrow: false

    contentWidth: width
    contentHeight: column.implicitHeight + topMargin + bottomMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    readonly property var computers: App.hub.computers || []

    // Re-evaluated now and then so "seen 5 min ago" moves on.
    property double now: Date.now()
    Timer { interval: 30000; running: view.visible; repeat: true; onTriggered: view.now = Date.now() }

    function ago(ms) {
        const s = Math.max(0, Math.round((view.now - ms) / 1000))
        return s < 90 ? "just now" : s < 5400 ? Math.round(s / 60) + " min ago"
             : s < 129600 ? Math.round(s / 3600) + " h ago" : Math.round(s / 86400) + " days ago"
    }
    function uptime(s) {
        const d = Math.floor(s / 86400), h = Math.floor((s % 86400) / 3600), m = Math.floor((s % 3600) / 60)
        return d > 0 ? d + " d " + h + " h" : h > 0 ? h + " h " + m + " min" : m + " min"
    }

    ColumnLayout {
        id: column
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 1000)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 20

        Column {
            Layout.fillWidth: true
            spacing: 4
            Text {
                text: "LUMEN AGENT · THROUGH LUMEN HUB"
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeEyebrow
                font.letterSpacing: 1.4
            }
            Text {
                text: "Computers"
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: view.narrow ? 32 : Theme.sizeH1
                font.weight: Font.DemiBold
                font.letterSpacing: -0.8
            }
        }

        Text {
            visible: view.computers.length === 0
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: App.hub.connected ? "No computers yet. A computer shows here once Lumen Agent runs on it."
                                    : "Computers come from Lumen Hub. They'll show here as soon as Lumen can reach the hub."
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeBody
        }

        Repeater {
            model: view.computers
            delegate: Rectangle {
                id: card
                required property var modelData
                readonly property var c: modelData

                Layout.fillWidth: true
                implicitHeight: body.implicitHeight + 40
                radius: Theme.radiusLg
                color: Theme.alpha(Theme.surface, 0.92)
                border.color: Theme.line
                opacity: c.present ? 1 : 0.75

                ColumnLayout {
                    id: body
                    x: 20; y: 20
                    width: parent.width - 40
                    spacing: 14

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Column {
                            Layout.fillWidth: true
                            spacing: 3
                            Text {
                                width: parent.width
                                elide: Text.ElideRight
                                text: card.c.name
                                color: Theme.text
                                font.family: Theme.fontDisplay
                                font.pixelSize: Theme.sizeH2
                                font.weight: Font.DemiBold
                            }
                            Text {
                                width: parent.width
                                elide: Text.ElideRight
                                text: [card.c.model, card.c.address].filter(x => x).join(" · ")
                                color: Theme.muted
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeSmall
                            }
                        }
                        // Online, or missing since it was last heard from: a dot and words, never colour alone.
                        Row {
                            spacing: 8
                            Rectangle {
                                anchors.verticalCenter: parent.verticalCenter
                                width: 8; height: 8; radius: 4
                                color: card.c.present ? Theme.ok : Theme.warn
                            }
                            Text {
                                text: card.c.present ? "Online" : "Missing · seen " + view.ago(card.c.lastSeen)
                                color: card.c.present ? Theme.text : Theme.warn
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeSmall
                            }
                        }
                    }

                    // What it reports.
                    Flow {
                        Layout.fillWidth: true
                        visible: card.c.present
                        spacing: 28
                        Stat {
                            value: Math.round(card.c.watts * 10) / 10 + " W"
                            label: card.c.measured ? "power, measured" : "power, estimated"
                        }
                        Stat { value: Math.round(card.c.cpuPercent) + "%"; label: "CPU" }
                        Stat {
                            visible: card.c.temperatureC > 0
                            value: Math.round(card.c.temperatureC) + "°C"
                            label: "temperature"
                        }
                        Stat { value: view.uptime(card.c.uptimeS); label: "up" }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: [card.c.os, card.c.version ? "Lumen Agent " + card.c.version : ""].filter(x => x).join(" · ")
                            color: Theme.faint
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeMeta
                        }
                        // A missing computer stays until it's forgotten; it comes back by itself if it reports again.
                        LumenButton {
                            visible: !card.c.present
                            kind: "danger"
                            text: "Forget"
                            onClicked: App.hub.forgetComputer(card.c.id)
                            Accessible.name: "Forget " + card.c.name
                        }
                    }
                }
            }
        }
    }

    component Stat: Column {
        property string value
        property string label
        spacing: 2
        Text {
            text: parent.value
            color: Theme.text
            font.family: Theme.fontDisplay
            font.pixelSize: 24
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
        }
        Text {
            text: parent.label
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeMeta
        }
    }
}
