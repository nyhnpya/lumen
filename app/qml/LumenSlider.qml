import QtQuick
import QtQuick.Controls
import LumenApp

// Slider for a device value. While dragged it reports `preview(value)` at most every
// previewThrottleMs (sent best effort); on release it reports `commit(value)` once (sent Reliable).
// When idle it follows `target`, so it always shows what the device was asked for or reports.
Slider {
    id: control

    property real target: 0
    property color trackColor: Theme.accent

    signal preview(real value)
    signal commit(real value)

    implicitWidth: 140
    implicitHeight: 24
    focusPolicy: Qt.StrongFocus

    // Follow the device unless the user has hold of the handle.
    Binding on value { value: control.target; when: !control.pressed && !throttle.running }

    property real lastSent: NaN
    onMoved: {
        if (!throttle.running) {
            lastSent = value
            preview(value)
            throttle.start()
        }
    }
    // Arrow keys press and release the slider too, so this covers the keyboard.
    onPressedChanged: if (!pressed) { throttle.stop(); commit(value) }

    Timer {
        id: throttle
        interval: (App.config.revision, App.config.value("previewThrottleMs"))
        onTriggered: {
            if (control.pressed && control.value !== control.lastSent) {
                control.lastSent = control.value
                control.preview(control.value)
                restart()
            }
        }
    }

    background: Item {
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control.availableWidth
        height: 4

        Rectangle {
            anchors.fill: parent
            radius: 2
            color: Theme.lineStrong
        }
        Rectangle {
            width: control.visualPosition * parent.width
            height: parent.height
            radius: 2
            color: control.trackColor
        }
    }

    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: 16
        height: 16
        radius: 8
        color: control.pressed ? Qt.lighter(control.trackColor, 1.15) : control.trackColor
        border.color: Theme.ink
        border.width: 2
        FocusRing { target: control; radius: 10 }
    }
}
