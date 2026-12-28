import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Setting a timer: a tap on a common length starts it; or hours, minutes and seconds, then Start.
// An optional label ("Pasta") names it on every screen. Near the top of the window, so an
// on-screen keyboard leaves it in view.
Popup {
    id: popup

    parent: Overlay.overlay
    x: parent ? (parent.width - width) / 2 : 0
    y: parent ? Math.max(16, Math.min(32, (parent.height - height) / 2)) : 32
    width: Math.min(parent ? parent.width - 32 : 520, 520)
    modal: true
    focus: true
    padding: 20
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property int hours: 0
    property int minutes: 10
    property int seconds: 0
    readonly property int customMs: ((hours * 60 + minutes) * 60 + seconds) * 1000

    readonly property var presets: [
        { name: "1 min", ms: 60000 }, { name: "3 min", ms: 180000 }, { name: "5 min", ms: 300000 },
        { name: "10 min", ms: 600000 }, { name: "15 min", ms: 900000 }, { name: "20 min", ms: 1200000 },
        { name: "30 min", ms: 1800000 }, { name: "45 min", ms: 2700000 }, { name: "1 h", ms: 3600000 },
    ]

    function start(ms) {
        if (App.hub.startTimer(label.text, ms))
            popup.close()
    }

    onOpened: {
        label.text = ""
        hours = 0
        minutes = 10
        seconds = 0
    }

    background: Rectangle {
        radius: Theme.radiusLg
        color: Theme.raised
        border.color: Theme.lineStrong
    }
    Overlay.modal: Rectangle { color: Qt.rgba(0.02, 0.02, 0.04, 0.6) }

    contentItem: ColumnLayout {
        spacing: 14

        Text {
            text: "New timer"
            color: Theme.text
            font.family: Theme.fontDisplay
            font.pixelSize: Theme.sizeH2
            font.weight: Font.DemiBold
        }
        LumenField {
            id: label
            Layout.fillWidth: true
            implicitHeight: 44
            placeholderText: "Label (optional): Pasta, Laundry…"
            maximumLength: 47
        }
        GridLayout {
            Layout.fillWidth: true
            columns: popup.width < 420 ? 3 : 5
            columnSpacing: 8
            rowSpacing: 8
            Repeater {
                model: popup.presets
                delegate: LumenButton {
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 44
                    text: modelData.name
                    onClicked: popup.start(modelData.ms)
                    Accessible.name: "Start a " + modelData.name + " timer"
                }
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.line }
        Flow {
            Layout.fillWidth: true
            spacing: 10
            Repeater {
                model: [
                    { unit: "h", to: 23, step: 1, key: "hours" },
                    { unit: "min", to: 59, step: 1, key: "minutes" },
                    { unit: "s", to: 59, step: 5, key: "seconds" },
                ]
                delegate: Row {
                    required property var modelData
                    spacing: 6
                    NumberField {
                        implicitWidth: 132
                        implicitHeight: 44
                        from: 0
                        to: modelData.to
                        step: modelData.step
                        live: true
                        value: popup[modelData.key]
                        onEdited: (v) => popup[modelData.key] = v
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.unit
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                Layout.fillWidth: true
                text: App.hub.connected ? "" : App.hub.loading ? "Loading your home…" : "Lumen Hub isn't connected."
                color: Theme.warn
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
                elide: Text.ElideRight
            }
            LumenButton {
                text: "Cancel"
                implicitHeight: 44
                onClicked: popup.close()
            }
            LumenButton {
                kind: "primary"
                implicitHeight: 44
                text: popup.customMs >= 1000 ? "Start " + Clock.length(popup.customMs) : "Start"
                enabled: popup.customMs >= 1000 && App.hub.connected
                onClicked: popup.start(popup.customMs)
            }
        }
    }
}
