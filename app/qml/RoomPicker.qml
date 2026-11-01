import QtQuick
import QtQuick.Layouts
import LumenApp

// Choose an existing room, "New room…" (a name you type; Lumen makes the id), or optionally none.
// Read `groupId` and `groupLabel`; both are empty for none or an unnamed new room.
ColumnLayout {
    id: picker

    property bool allowNone: true
    property string exclude          // a groupId to leave out, e.g. the light's current room
    readonly property bool creating: combo.currentIndex === combo.count - 1
    readonly property string groupId: creating ? (newName.text.trim() ? newId : "")
                                     : combo.currentIndex >= 0 && combo.model[combo.currentIndex] ? combo.model[combo.currentIndex].groupId : ""
    readonly property string groupLabel: creating ? newName.text.trim()
                                        : combo.currentIndex >= 0 && combo.model[combo.currentIndex] ? combo.model[combo.currentIndex].name : ""
    property string newId: App.manager.newGroupId()

    spacing: 8

    LumenCombo {
        id: combo
        Layout.fillWidth: true
        // Rebuilt when rooms come or go (not on every light update, which would reset the choice).
        model: (App.rooms.count,
                (picker.allowNone ? [{ groupId: "", name: "No room" }] : [])
                    .concat(App.rooms.choices().filter(r => r.groupId !== picker.exclude))
                    .concat([{ groupId: "", name: "New room…" }]))
        textRole: "name"
        onActivated: if (picker.creating) { picker.newId = App.manager.newGroupId(); newName.forceActiveFocus() }
        Accessible.name: "Room"
    }
    LumenField {
        id: newName
        Layout.fillWidth: true
        visible: picker.creating
        maximumLength: 32
        placeholderText: "New room's name, e.g. Mark's Office"
    }
}
