import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Make or change a schedule: which lights, on (with a look) or off, when (a time, or the sun with an
// offset), on which days, and whether to turn off again. Saving sends it to Lumen Hub, whose answer
// then shows in the list. `describe` turns a schedule into the sentence shown at the bottom.
Popup {
    id: editor

    property bool narrow: false
    property var describe: s => ""
    property bool isNew: true
    property var s: ({})          // the schedule being edited (AutomationsView's keys)
    property bool pickLights: false

    readonly property var defaults: ({
        name: "", enabled: true, days: 0x7F, atKind: "sunset", atMinutes: 0, turnOn: true,
        brightness: null, hue: null, saturation: null, kelvin: null, fadeMs: -1, targets: [],
        offAfterMinutes: 0, offAtKind: "", offAtMinutes: 23 * 60
    })

    function openNew(preset) {
        s = Object.assign({ id: App.hub.newScheduleId() }, defaults, preset || {})
        isNew = true
        pickLights = false
        open()
    }
    function openExisting(schedule) {
        s = Object.assign({}, defaults, schedule)
        isNew = false
        pickLights = s.targets.some(t => t.length === 17)   // "lifx-" and a 12-digit serial: a light
        open()
    }
    // Changes one key; reassigning `s` updates every binding on it.
    function set(key, value) {
        const c = Object.assign({}, s)
        c[key] = value
        s = c
    }
    function has(key) { return s[key] !== null && s[key] !== undefined }
    function toggleTarget(id) {
        set("targets", s.targets.includes(id) ? s.targets.filter(t => t !== id) : s.targets.concat([id]))
    }
    function save() {
        const out = Object.assign({}, s)
        if (!out.name.trim())
            out.name = editor.describe(out).split(",")[0]
        App.hub.saveSchedule(out)
        close()
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - 32 : 640, 640)
    height: Math.min(parent ? parent.height - 48 : 720, body.implicitHeight + 48)
    modal: true
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    background: Rectangle {
        radius: Theme.radiusLg
        color: Theme.raised
        border.color: Theme.lineStrong
    }
    Overlay.modal: Rectangle { color: Qt.rgba(0.02, 0.02, 0.04, 0.6) }

    component Heading: Text {
        color: Theme.muted
        font.family: Theme.fontBody
        font.pixelSize: Theme.sizeEyebrow
        font.weight: Font.Medium
        font.letterSpacing: 1.4
        Layout.topMargin: 6
    }
    component Note: Text {
        color: Theme.muted
        font.family: Theme.fontBody
        font.pixelSize: Theme.sizeSmall
        wrapMode: Text.Wrap
    }

    contentItem: Flickable {
        clip: true
        contentWidth: width
        contentHeight: body.implicitHeight + 48
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: body
            x: 24
            y: 24
            width: parent.width - 48
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: editor.isNew ? "New schedule" : "Schedule"
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: Theme.sizeH2
                    font.weight: Font.DemiBold
                }
                Text {
                    text: editor.s.enabled ? "On" : "Off"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }
                GlowSwitch {
                    checked: editor.s.enabled === true
                    onClicked: editor.set("enabled", !editor.s.enabled)
                    Accessible.name: "Schedule on"
                }
            }

            LumenField {
                Layout.fillWidth: true
                text: editor.s.name || ""
                placeholderText: "Name (optional)"
                onTextEdited: editor.set("name", text)
                Accessible.name: "Name"
            }

            // Which lights.
            Heading { text: "LIGHTS" }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                Chip {
                    text: "Every light"
                    selected: editor.s.targets !== undefined && editor.s.targets.length === 0
                    onClicked: { editor.set("targets", []); editor.pickLights = false }
                }
                Repeater {
                    model: App.rooms.all()
                    delegate: Chip {
                        required property var modelData
                        readonly property string hubId: "lifx-" + modelData.groupId
                        visible: modelData.groupId !== "none" && modelData.groupId.length === 32
                        text: modelData.name
                        selected: editor.s.targets !== undefined && editor.s.targets.includes(hubId)
                        onClicked: editor.toggleTarget(hubId)
                    }
                }
                Chip {
                    text: editor.pickLights ? "Hide lights" : "Single lights…"
                    onClicked: editor.pickLights = !editor.pickLights
                }
            }
            LightPicker {
                Layout.fillWidth: true
                visible: editor.pickLights
                selected: (editor.s.targets || []).filter(t => t.length === 17)
                          .map(t => t.slice(5).match(/../g).join(":"))
                onSelectedChanged: {
                    if (!visible)
                        return
                    const lights = selected.map(serial => "lifx-" + serial.replace(/:/g, ""))
                    const rooms = (editor.s.targets || []).filter(t => t.length !== 17)
                    const next = rooms.concat(lights)
                    if (JSON.stringify(next) !== JSON.stringify(editor.s.targets))
                        editor.set("targets", next)
                }
            }

            // What it does.
            Heading { text: "DO" }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                Chip { text: "Turn on"; selected: editor.s.turnOn === true; onClicked: editor.set("turnOn", true) }
                Chip { text: "Turn off"; selected: editor.s.turnOn === false; onClicked: editor.set("turnOn", false) }
            }

            GridLayout {
                Layout.fillWidth: true
                visible: editor.s.turnOn === true
                columns: 2
                columnSpacing: 14
                rowSpacing: 10

                Chip {
                    text: editor.has("brightness") ? "Brightness " + Math.round(editor.s.brightness * 100) + "%" : "Keep brightness"
                    selected: editor.has("brightness")
                    onClicked: editor.set("brightness", editor.has("brightness") ? null : 0.6)
                }
                LumenSlider {
                    Layout.fillWidth: true
                    enabled: editor.has("brightness")
                    opacity: enabled ? 1 : 0.3
                    from: 0.01
                    to: 1
                    target: editor.has("brightness") ? editor.s.brightness : 0.6
                    onPreview: v => editor.set("brightness", v)
                    onCommit: v => editor.set("brightness", v)
                    Accessible.name: "Brightness"
                }

                Flow {
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                    spacing: 8
                    Chip {
                        text: "Keep colour"
                        selected: !editor.has("kelvin") && !editor.has("hue")
                        onClicked: { editor.set("kelvin", null); editor.set("hue", null); editor.set("saturation", null) }
                    }
                    Chip {
                        text: "White"
                        selected: editor.has("kelvin") && !(editor.has("hue") && editor.s.saturation > 0.05)
                        onClicked: { editor.set("hue", null); editor.set("saturation", 0); editor.set("kelvin", editor.has("kelvin") ? editor.s.kelvin : 2700) }
                    }
                    Chip {
                        text: "Colour"
                        selected: editor.has("hue") && editor.s.saturation > 0.05
                        onClicked: { editor.set("kelvin", null); editor.set("saturation", 1); editor.set("hue", editor.has("hue") ? editor.s.hue : 30) }
                    }
                }
                Text {
                    visible: editor.has("kelvin") && !(editor.has("hue") && editor.s.saturation > 0.05)
                    text: (editor.s.kelvin || 2700) + " K"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                    font.features: { "tnum": 1 }
                }
                LumenSlider {
                    Layout.fillWidth: true
                    visible: editor.has("kelvin") && !(editor.has("hue") && editor.s.saturation > 0.05)
                    from: 1500
                    to: 9000
                    stepSize: 50
                    target: editor.s.kelvin || 2700
                    onPreview: v => editor.set("kelvin", Math.round(v))
                    onCommit: v => editor.set("kelvin", Math.round(v))
                    Accessible.name: "White temperature"
                }
                Text {
                    visible: editor.has("hue") && editor.s.saturation > 0.05
                    text: Math.round(editor.s.hue || 0) + "°"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                    font.features: { "tnum": 1 }
                }
                LumenSlider {
                    Layout.fillWidth: true
                    visible: editor.has("hue") && editor.s.saturation > 0.05
                    from: 0
                    to: 359
                    trackColor: Qt.hsva((editor.s.hue || 0) / 360, 1, 1, 1)
                    target: editor.s.hue || 0
                    onPreview: v => editor.set("hue", v)
                    onCommit: v => editor.set("hue", v)
                    Accessible.name: "Colour"
                }

                Text {
                    text: "Fade"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: [{ t: "Usual", ms: -1 }, { t: "Instant", ms: 0 }, { t: "1 min", ms: 60000 },
                                { t: "10 min", ms: 600000 }, { t: "30 min", ms: 1800000 }]
                        delegate: Chip {
                            required property var modelData
                            text: modelData.t
                            selected: editor.s.fadeMs === modelData.ms
                            onClicked: editor.set("fadeMs", modelData.ms)
                        }
                    }
                }
            }

            // When.
            Heading { text: "WHEN" }
            MomentPicker {
                Layout.fillWidth: true
                kind: editor.s.atKind || "time"
                minutes: editor.s.atMinutes || 0
                onPicked: (k, m) => { editor.set("atKind", k); editor.set("atMinutes", m) }
            }
            Note {
                Layout.fillWidth: true
                visible: (editor.s.atKind || "time") !== "time" && !App.hub.place.known
                text: "Set where home is (at the top of Automations) for this to run."
                color: Theme.warn
            }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                Chip { text: "Every day"; selected: editor.s.days === 0x7F; onClicked: editor.set("days", 0x7F) }
                Chip { text: "Weekdays"; selected: editor.s.days === 0x3E; onClicked: editor.set("days", 0x3E) }
                Chip { text: "Weekends"; selected: editor.s.days === 0x41; onClicked: editor.set("days", 0x41) }
            }
            Flow {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"]
                    delegate: Chip {
                        required property string modelData
                        required property int index
                        text: modelData
                        selected: (editor.s.days & (1 << index)) !== 0
                        onClicked: editor.set("days", editor.s.days ^ (1 << index))
                        Accessible.name: modelData
                    }
                }
            }

            // Then off again.
            Heading { text: "THEN"; visible: editor.s.turnOn === true }
            RowLayout {
                Layout.fillWidth: true
                visible: editor.s.turnOn === true
                spacing: 10
                GlowSwitch {
                    checked: editor.s.offAfterMinutes > 0
                    onClicked: editor.set("offAfterMinutes", editor.s.offAfterMinutes > 0 ? 0 : 240)
                    Accessible.name: "Turn off after a while"
                }
                Text {
                    text: "Turn off after"
                    color: Theme.text
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeBody
                }
                NumberField {
                    enabled: editor.s.offAfterMinutes > 0
                    value: Math.floor((editor.s.offAfterMinutes || 240) / 60)
                    from: 0
                    to: 167
                    live: true
                    onEdited: v => editor.set("offAfterMinutes", Math.max(1, v * 60 + (editor.s.offAfterMinutes % 60)))
                    Accessible.name: "Hours"
                }
                Text { text: "h"; color: Theme.muted; font.family: Theme.fontBody; font.pixelSize: Theme.sizeSmall }
                NumberField {
                    enabled: editor.s.offAfterMinutes > 0
                    value: (editor.s.offAfterMinutes || 240) % 60
                    from: 0
                    to: 59
                    step: 5
                    live: true
                    onEdited: v => editor.set("offAfterMinutes", Math.max(1, Math.floor(editor.s.offAfterMinutes / 60) * 60 + v))
                    Accessible.name: "Minutes"
                }
                Text { text: "min"; color: Theme.muted; font.family: Theme.fontBody; font.pixelSize: Theme.sizeSmall }
                Item { Layout.fillWidth: true }
            }
            RowLayout {
                Layout.fillWidth: true
                visible: editor.s.turnOn === true
                spacing: 10
                GlowSwitch {
                    checked: !!editor.s.offAtKind
                    onClicked: editor.set("offAtKind", editor.s.offAtKind ? "" : "time")
                    Accessible.name: "Turn off at a set time"
                }
                Text {
                    text: editor.s.offAfterMinutes > 0 ? "or turn off at (whichever is first)" : "Turn off at"
                    color: Theme.text
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeBody
                }
                Item { Layout.fillWidth: true }
            }
            MomentPicker {
                Layout.fillWidth: true
                visible: editor.s.turnOn === true && !!editor.s.offAtKind
                kind: editor.s.offAtKind || "time"
                minutes: editor.s.offAtMinutes || 0
                onPicked: (k, m) => { editor.set("offAtKind", k); editor.set("offAtMinutes", m) }
            }

            // In words, then save.
            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: 8
                implicitHeight: summary.implicitHeight + 24
                radius: Theme.radiusMd
                color: Theme.accentWash
                Text {
                    id: summary
                    x: 14
                    y: 12
                    width: parent.width - 28
                    wrapMode: Text.Wrap
                    text: editor.s.days === 0 ? "Pick at least one day." : editor.describe(editor.s) + "."
                    color: Theme.text
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                LumenButton {
                    visible: !editor.isNew
                    kind: "ghost"
                    text: "Delete"
                    onClicked: { App.hub.removeSchedule(editor.s.id); editor.close() }
                }
                Item { Layout.fillWidth: true }
                LumenButton {
                    kind: "ghost"
                    text: "Cancel"
                    onClicked: editor.close()
                }
                LumenButton {
                    text: "Save"
                    enabled: editor.s.days > 0 && App.hub.status === "connected"
                    onClicked: editor.save()
                }
            }
        }
    }
}
