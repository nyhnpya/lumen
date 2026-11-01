import QtQuick
import QtQuick.Layouts
import LumenApp

// A light's HomeKit or Matter setup code: whether one is saved, with add, reveal, copy and remove.
// `light` is a serial or a MAC suffix. The code itself stays hidden until asked for.
ColumnLayout {
    id: row

    required property string light
    property string mode: ""        // "", "add", "remove"
    property string revealed: ""

    readonly property bool saved: (App.setupCodes.revision, App.setupCodes.has(light))
    readonly property string kind: (App.setupCodes.revision, App.setupCodes.kind(light))
    readonly property string note: (App.setupCodes.revision, App.setupCodes.note(light))

    onLightChanged: { mode = ""; revealed = "" }
    spacing: 8

    RowLayout {
        Layout.fillWidth: true
        visible: row.mode === ""
        spacing: 8

        Text {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: !App.setupCodes.supported ? "Saving setup codes isn't supported on this platform yet"
                : row.revealed ? row.kind + " code " + row.revealed
                : row.saved ? row.kind + " code saved" + (row.note ? " · " + row.note : "")
                : "No setup code saved"
            color: row.revealed ? Theme.text : row.saved ? Theme.ok : Theme.muted
            font.family: row.revealed ? Theme.fontMono : Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }
        LumenButton {
            visible: row.saved
            kind: "ghost"
            text: row.revealed ? "Hide" : "Reveal"
            onClicked: row.revealed = row.revealed ? "" : App.setupCodes.reveal(row.light)
        }
        LumenButton {
            visible: row.saved
            kind: "ghost"
            text: "Copy"
            onClicked: {
                clipboard.text = App.setupCodes.reveal(row.light)
                clipboard.selectAll()
                clipboard.copy()
                clipboard.text = ""
            }
        }
        LumenButton {
            visible: App.setupCodes.supported
            kind: "ghost"
            text: row.saved ? "Remove" : "Add code"
            onClicked: row.mode = row.saved ? "remove" : "add"
        }
    }

    // Add: the code (typed, or the X-HM:// text from scanning the QR) and an optional note.
    ColumnLayout {
        Layout.fillWidth: true
        visible: row.mode === "add"
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            LumenField {
                id: codeField
                Layout.fillWidth: true
                placeholderText: "123-45-678, X-HM://…, or Matter code"
                font.family: Theme.fontMono
                onAccepted: saveButton.clicked()
                Keys.onEscapePressed: row.mode = ""
            }
            LumenField {
                id: noteField
                Layout.preferredWidth: 160
                placeholderText: "Note (optional)"
                onAccepted: saveButton.clicked()
            }
        }
        RowLayout {
            spacing: 8
            LumenButton {
                id: saveButton
                kind: "primary"
                text: "Save to Keychain"
                enabled: codeField.text.trim().length > 0
                onClicked: {
                    if (App.setupCodes.save(row.light, codeField.text, noteField.text)) {
                        codeField.text = ""
                        noteField.text = ""
                        row.mode = ""
                    }
                }
            }
            LumenButton { kind: "ghost"; text: "Cancel"; onClicked: row.mode = "" }
        }
        Text {
            visible: !!App.setupCodes.error
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: App.setupCodes.error
            color: Theme.crit
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }
    }

    // Remove needs a second click: the code may exist nowhere else.
    Flow {
        Layout.fillWidth: true
        visible: row.mode === "remove"
        spacing: 8
        Text {
            height: 34
            verticalAlignment: Text.AlignVCenter
            text: "Remove this code? Make sure you have it somewhere else."
            color: Theme.warn
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }
        LumenButton {
            kind: "danger"
            text: "Remove"
            onClicked: { App.setupCodes.remove(row.light); row.revealed = ""; row.mode = "" }
        }
        LumenButton { kind: "ghost"; text: "Cancel"; onClicked: row.mode = "" }
    }

    // Copying goes through an off-screen text edit, the portable way to reach the clipboard from QML.
    TextEdit { id: clipboard; visible: false }
}
