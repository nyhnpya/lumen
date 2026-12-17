import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Adding a weather area: type a place, Lumen Hub looks it up, pick one of what it found. Sits near
// the top of the window so an on-screen keyboard leaves it in view.
Popup {
    id: popup

    signal added()

    parent: Overlay.overlay
    x: parent ? (parent.width - width) / 2 : 0
    y: 32
    width: Math.min(parent ? parent.width - 32 : 520, 520)
    modal: true
    focus: true
    padding: 20
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    readonly property var search: App.hub.weatherSearch || ({})
    readonly property bool current: search.text !== undefined && search.text === field.text.trim()

    onOpened: {
        field.text = ""
        field.forceActiveFocus()
    }

    // Ask the hub once typing pauses.
    Timer {
        id: pause
        interval: 500
        onTriggered: {
            if (field.text.trim().length >= 2)
                App.hub.weatherSearchFor(field.text.trim())
        }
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
            text: "Add an area"
            color: Theme.text
            font.family: Theme.fontDisplay
            font.pixelSize: Theme.sizeH2
            font.weight: Font.DemiBold
        }
        LumenField {
            id: field
            Layout.fillWidth: true
            implicitHeight: 44
            placeholderText: "A town or city"
            inputMethodHints: Qt.ImhNoPredictiveText
            onTextEdited: pause.restart()
            onAccepted: { pause.stop(); pause.triggered() }
        }

        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            visible: text !== ""
            text: field.text.trim().length < 2 ? ""
                : popup.search.busy ? "Looking it up…"
                : popup.current && popup.search.error ? popup.search.error
                : popup.current && (popup.search.results || []).length === 0 ? "Nothing found by that name."
                : ""
            color: popup.current && popup.search.error ? Theme.warn : Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }

        Column {
            Layout.fillWidth: true
            visible: popup.current
            Repeater {
                model: popup.current ? popup.search.results || [] : []
                delegate: AbstractButton {
                    id: row
                    required property var modelData
                    width: parent.width
                    implicitHeight: 56
                    Accessible.name: modelData.name + ", " + modelData.region
                    onClicked: {
                        App.hub.weatherAdd(modelData)
                        popup.added()
                        popup.close()
                    }
                    background: Rectangle {
                        radius: Theme.radiusMd
                        color: row.down ? Theme.line : row.hovered ? Qt.rgba(1, 1, 1, 0.03) : "transparent"
                    }
                    contentItem: Column {
                        leftPadding: 10
                        topPadding: 8
                        spacing: 2
                        Text {
                            text: row.modelData.name
                            color: Theme.text
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeBody
                        }
                        Text {
                            text: row.modelData.region
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                        }
                    }
                }
            }
        }

        LumenButton {
            Layout.alignment: Qt.AlignRight
            kind: "ghost"
            text: "Cancel"
            onClicked: popup.close()
        }
    }
}
