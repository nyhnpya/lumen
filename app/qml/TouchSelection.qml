import QtQuick

// Word selection by touch for a text field (TextInput, TextField, TextEdit or TextArea). Qt selects
// a word on a double-click only from a mouse or trackpad; a double-tap on a touch screen does
// nothing (QQuickTextInput::mouseDoubleClickEvent). On a wall panel: double-tap selects the word,
// a third tap selects everything. Put it inside the field, or set `field`.
TapHandler {
    id: handler

    property Item field: parent

    acceptedDevices: PointerDevice.TouchScreen
    // iPadOS selects by touch itself, with its own handles: this would fight it.
    enabled: Qt.platform.os !== "ios"
    // Selecting runs on release, after the field's own press has placed the cursor.
    onTapped: (eventPoint, button) => {
        if (tapCount === 2) {
            handler.field.forceActiveFocus()
            const p = handler.field.mapFromItem(handler.parent, eventPoint.position)
            handler.field.cursorPosition = handler.field.positionAt(p.x, p.y)
            handler.field.selectWord()
        } else if (tapCount >= 3) {
            handler.field.selectAll()
        }
    }
}
