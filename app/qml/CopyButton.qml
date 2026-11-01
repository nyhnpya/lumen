import QtQuick
import LumenApp

// Copies `content` (or what `provide()` returns, read at click time) to the clipboard, and says so.
LumenButton {
    id: button

    property string content
    property var provide: null       // optional function returning the text, for large or live content
    property string label: "Copy"

    kind: "ghost"
    text: done.running ? "Copied" : label
    onClicked: {
        sink.text = provide ? provide() : content
        sink.selectAll()
        sink.copy()
        sink.text = ""
        done.restart()
    }

    Timer { id: done; interval: 1500 }
    // QML has no clipboard API of its own; an off-screen text edit is the portable way in.
    TextEdit { id: sink; visible: false }
}
