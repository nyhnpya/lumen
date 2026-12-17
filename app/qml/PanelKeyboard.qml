import QtQuick
import QtQuick.VirtualKeyboard
import QtQuick.VirtualKeyboard.Settings

// The wall panel's on-screen keyboard (Main loads it, full window, with --panel): it rises from
// the bottom whenever a text field has focus, with digits only for fields that take numbers.
Item {
    readonly property bool active: input.active
    readonly property real boardHeight: input.height

    Component.onCompleted: {
        VirtualKeyboardSettings.locale = "en_US"
        VirtualKeyboardSettings.activeLocales = ["en_US"]
    }

    InputPanel {
        id: input
        width: parent.width
        y: active ? parent.height - height : parent.height
        Behavior on y { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
    }
}
