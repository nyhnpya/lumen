import QtQuick
import QtQuick.Controls
import LumenApp

// Whole-number entry with − / + steppers. Reports `edited(value)` when the user commits a value
// (Enter, focus out, or a stepper); otherwise shows `value`.
FocusScope {
    id: field

    property int value: 0
    property int from: 0
    property int to: 100
    property int step: 1
    property bool live: false       // report while typing, not only on Enter or focus out
    signal edited(int value)

    implicitWidth: 156
    implicitHeight: 34

    function commit(v) {
        const clamped = Math.max(from, Math.min(to, Math.round(v)))
        input.text = clamped
        if (clamped !== value)
            edited(clamped)
    }

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: Theme.raised
        border.color: input.activeFocus ? Theme.accent : Theme.lineStrong
    }

    Stepper { id: minus; anchors.left: parent.left; text: "−"; onClicked: field.commit(field.value - field.step) }

    TextInput {
        id: input
        anchors.left: minus.right
        anchors.right: plus.left
        anchors.verticalCenter: parent.verticalCenter
        horizontalAlignment: TextInput.AlignHCenter
        text: field.value
        color: Theme.text
        selectionColor: Theme.alpha(Theme.accent, 0.4)
        font.family: Theme.fontMono
        font.pixelSize: Theme.sizeSmall
        validator: IntValidator { bottom: Math.min(0, field.from); top: field.to }
        focus: true
        onEditingFinished: field.commit(Number(text))
        // Live: each keystroke that makes a whole number reports it, so what shows is what's kept
        // even if nothing commits it (a click on a button that takes no focus, say).
        onTextEdited: {
            if (field.live && acceptableInput && text !== "") {
                const v = Math.max(field.from, Math.min(field.to, Number(text)))
                if (v !== field.value)
                    field.edited(v)
            }
        }
        TouchSelection {}
        Keys.onUpPressed: field.commit(field.value + field.step)
        Keys.onDownPressed: field.commit(field.value - field.step)
        // Keep showing the stored value unless the user is mid-edit.
        Connections {
            target: field
            function onValueChanged() { if (!input.activeFocus) input.text = field.value }
        }
    }

    Stepper { id: plus; anchors.right: parent.right; text: "+"; onClicked: field.commit(field.value + field.step) }

    component Stepper: AbstractButton {
        width: 34
        height: field.height
        focusPolicy: Qt.NoFocus
        contentItem: Text {
            text: parent.text
            color: parent.hovered ? Theme.text : Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: 16
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Item {}
    }
}
