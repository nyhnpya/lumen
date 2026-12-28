import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Making or changing a light group: its name, and its lights from any rooms (tap a room's name for
// all of it). Lumen Hub keeps the group, so every screen has it.
Popup {
    id: popup

    property var group: null   // the one being changed; null for a new one

    function openNew() { group = null; open() }
    function openGroup(g) { group = g; open() }

    parent: Overlay.overlay
    x: parent ? (parent.width - width) / 2 : 0
    y: parent ? Math.max(16, Math.min(32, (parent.height - height) / 2)) : 32
    width: Math.min(parent ? parent.width - 32 : 560, 560)
    height: parent ? Math.min(implicitHeight, parent.height - 64) : implicitHeight
    modal: true
    focus: true
    padding: 20
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    onOpened: {
        name.text = group ? group.name : ""
        picker.selected = group ? group.lights.slice() : []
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
            text: popup.group ? "Change group" : "New group"
            color: Theme.text
            font.family: Theme.fontDisplay
            font.pixelSize: Theme.sizeH2
            font.weight: Font.DemiBold
        }

        LumenField {
            id: name
            Layout.fillWidth: true
            maximumLength: 32
            placeholderText: "Name, like Downstairs"
        }

        Text {
            Layout.fillWidth: true
            text: picker.selected.length + (picker.selected.length === 1 ? " light" : " lights")
                  + " · tap a room for all of it"
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: Math.min(picker.implicitHeight, 420)
            contentHeight: picker.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            LightPicker {
                id: picker
                width: parent.width
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            LumenButton {
                visible: popup.group !== null
                kind: "ghost"
                implicitHeight: 44
                text: "Delete"
                onClicked: {
                    App.hub.removeGroup(popup.group.id)
                    popup.close()
                }
            }
            Item { Layout.fillWidth: true }
            LumenButton {
                text: "Cancel"
                implicitHeight: 44
                onClicked: popup.close()
            }
            LumenButton {
                kind: "primary"
                implicitHeight: 44
                text: "Save"
                enabled: name.text.trim() !== "" && picker.selected.length > 0 && App.hub.connected
                onClicked: {
                    if (App.hub.putGroup(popup.group ? popup.group.id : "", name.text, picker.selected))
                        popup.close()
                }
            }
        }
    }
}
