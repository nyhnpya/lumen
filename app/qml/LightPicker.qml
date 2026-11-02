import QtQuick
import QtQuick.Layouts
import LumenApp

// Choose lights, grouped by room: tap a light to toggle it, or the room's name to select (or clear)
// the whole room. `selected` holds serials; `exclude` leaves one light out (the one being copied).
Column {
    id: picker

    property var selected: []
    property string exclude

    spacing: 10

    function toggle(serial) {
        selected = selected.includes(serial) ? selected.filter(s => s !== serial) : selected.concat([serial])
    }

    Repeater {
        model: App.rooms
        delegate: Column {
            id: roomEntry
            required property var room
            readonly property var choices: room.devices.filter(d => d.serial !== picker.exclude)
            readonly property bool all: choices.length > 0 && choices.every(d => picker.selected.includes(d.serial))
            visible: choices.length > 0
            width: picker.width
            spacing: 6

            Chip {
                text: roomEntry.room.name + (roomEntry.all ? "  ✓" : "")
                selected: roomEntry.all
                onClicked: {
                    const serials = roomEntry.choices.map(d => d.serial)
                    picker.selected = roomEntry.all ? picker.selected.filter(s => !serials.includes(s))
                                                    : picker.selected.concat(serials.filter(s => !picker.selected.includes(s)))
                }
                Accessible.name: "Select all in " + roomEntry.room.name
            }
            Flow {
                width: parent.width
                spacing: 6
                leftPadding: 12
                Repeater {
                    model: roomEntry.choices
                    delegate: Chip {
                        required property var modelData
                        text: modelData.label || modelData.serial
                        swatch: modelData.online && modelData.powered ? modelData.color : Theme.unlit
                        selected: picker.selected.includes(modelData.serial)
                        enabled: modelData.online
                        opacity: enabled ? 1 : 0.4
                        onClicked: picker.toggle(modelData.serial)
                    }
                }
            }
        }
    }
}
