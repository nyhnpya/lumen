import QtQuick
import QtQuick.Layouts
import LumenApp

// A moment of the home's day: a time, or sunrise, sunset, dawn or dusk with an offset before or
// after it. Reports `picked(kind, minutes)`: minutes after midnight for a time, the offset (negative
// is before) for the sun.
ColumnLayout {
    id: picker

    property string kind: "time"
    property int minutes: 0
    signal picked(string kind, int minutes)

    readonly property bool isTime: kind === "time"
    readonly property int offset: Math.abs(minutes)
    // Before or after the sun. Kept apart from `minutes` because at 0 the two are the same number,
    // and a choice made before the offset is typed has to stick.
    property bool before: minutes < 0
    onMinutesChanged: if (minutes !== 0) before = minutes < 0

    spacing: 8

    Flow {
        Layout.fillWidth: true
        spacing: 8
        Repeater {
            model: [{ k: "time", t: "Time" }, { k: "sunrise", t: "Sunrise" }, { k: "sunset", t: "Sunset" },
                    { k: "dawn", t: "Dawn" }, { k: "dusk", t: "Dusk" }]
            delegate: Chip {
                required property var modelData
                text: modelData.t
                selected: picker.kind === modelData.k
                // A time keeps a sensible hour; the sun starts at the event itself.
                onClicked: picker.picked(modelData.k, modelData.k === "time" ? (picker.isTime ? picker.minutes : 18 * 60)
                                                                              : (picker.isTime ? 0 : picker.minutes))
            }
        }
    }

    // A time: hours and minutes.
    RowLayout {
        visible: picker.isTime
        spacing: 8
        NumberField {
            value: Math.floor(picker.minutes / 60)
            from: 0
            to: 23
            live: true
            onEdited: v => picker.picked("time", v * 60 + picker.minutes % 60)
            Accessible.name: "Hour"
        }
        Text { text: ":"; color: Theme.muted; font.family: Theme.fontBody; font.pixelSize: Theme.sizeBody }
        NumberField {
            value: picker.minutes % 60
            from: 0
            to: 59
            step: 5
            live: true
            onEdited: v => picker.picked("time", Math.floor(picker.minutes / 60) * 60 + v)
            Accessible.name: "Minute"
        }
        Text {
            text: "(24-hour)"
            color: Theme.faint
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeMeta
        }
    }

    // The sun: so many minutes before or after.
    RowLayout {
        visible: !picker.isTime
        spacing: 8
        NumberField {
            value: picker.offset
            from: 0
            to: 720
            step: 5
            live: true
            onEdited: v => picker.picked(picker.kind, picker.before ? -v : v)
            Accessible.name: "Minutes before or after"
        }
        Text { text: "min"; color: Theme.muted; font.family: Theme.fontBody; font.pixelSize: Theme.sizeSmall }
        Chip {
            text: "before"
            selected: picker.before
            onClicked: { picker.before = true; picker.picked(picker.kind, -picker.offset) }
        }
        Chip {
            text: "after"
            selected: !picker.before
            onClicked: { picker.before = false; picker.picked(picker.kind, picker.offset) }
        }
    }
}
