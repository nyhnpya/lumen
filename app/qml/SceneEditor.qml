import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Editing one of Lumen Home's scenes: its name and fade, and each light in it — on or off, how
// bright, what colour or white — with lights added from any room or taken out. Nothing changes until
// Save, which sends the scene whole to Lumen Hub; "Try on the lights" shows the edit on the lights
// themselves first.
Popup {
    id: editor

    property bool narrow: false
    property string sceneId
    property string name
    property int fadeMs: 500
    property var lights: []          // SceneStore.lights()'s maps, edited here
    property int openLight: -1       // the light whose colour is open
    property bool adding: false

    function openScene(id, sceneName, fade) {
        sceneId = id
        name = sceneName
        fadeMs = fade
        lights = App.scenes.lights(id)
        openLight = -1
        adding = false
        picker.selected = []
        nameField.text = sceneName
        open()
    }
    // Changes one value of one light; reassigning `lights` updates every binding on it. Colour and
    // power changed here are the scene's to set from now on.
    function set(i, key, value) {
        const copy = lights.slice()
        const l = Object.assign({}, copy[i])
        l[key] = value
        if (key === "powered")
            l.fields = l.fields | 16
        else if (key === "hue" || key === "saturation" || key === "brightness" || key === "kelvin")
            l.fields = l.fields | 15
        copy[i] = l
        lights = copy
    }
    function removeLight(i) {
        const copy = lights.slice()
        copy.splice(i, 1)
        lights = copy
        openLight = -1
    }
    function addPicked() {
        const have = lights.map(l => l.serial)
        const added = picker.selected.filter(s => !have.includes(s)).map(s => App.scenes.lightNow(s)).filter(m => m.serial)
        lights = lights.concat(added)
        adding = false
        picker.selected = []
    }
    // What a light would look like: its colour, or its white from the temperature; dimmer when dim.
    function kelvinColor(k) {
        const t = k / 100
        const clamp = v => Math.max(0, Math.min(255, v)) / 255
        const r = t <= 66 ? 255 : 329.7 * Math.pow(t - 60, -0.1332)
        const g = t <= 66 ? 99.47 * Math.log(t) - 161.12 : 288.12 * Math.pow(t - 60, -0.0755)
        const b = t >= 66 ? 255 : t <= 19 ? 0 : 138.52 * Math.log(t - 10) - 305.04
        return Qt.rgba(clamp(r), clamp(g), clamp(b), 1)
    }
    function swatch(l) {
        if (!l.powered)
            return Theme.unlit
        const base = l.saturation > 0.04 ? Qt.hsva(l.hue / 360, l.saturation, 1, 1) : kelvinColor(l.kelvin)
        return Theme.shade(base, 0.35 + 0.65 * l.brightness)
    }

    parent: Overlay.overlay
    x: parent ? (parent.width - width) / 2 : 0
    y: narrow ? 16 : 32
    width: Math.min(parent ? parent.width - 32 : 720, 720)
    height: parent ? parent.height - (narrow ? 32 : 64) : 800
    modal: true
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape

    background: Rectangle {
        radius: Theme.radiusLg
        color: Theme.raised
        border.color: Theme.lineStrong
    }
    Overlay.modal: Rectangle { color: Qt.rgba(0.02, 0.02, 0.04, 0.6) }

    contentItem: ColumnLayout {
        spacing: 0

        // Name and fade.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: 20
            spacing: 12
            Text {
                text: "Edit scene"
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: Theme.sizeH2
                font.weight: Font.DemiBold
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                LumenField {
                    id: nameField
                    Layout.fillWidth: true
                    implicitHeight: 44
                    placeholderText: "Scene name"
                    Accessible.name: "Scene name"
                }
                NumberField {
                    value: editor.fadeMs
                    from: 0
                    to: 60000
                    step: 250
                    onEdited: v => editor.fadeMs = v
                    Accessible.name: "Fade in milliseconds"
                }
                Text {
                    text: "ms fade"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.line }

        // The lights, or the picker adding more.
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentHeight: list.implicitHeight + 24
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}

            ColumnLayout {
                id: list
                x: 20
                y: 12
                width: parent.width - 40
                spacing: 4

                Text {
                    visible: !editor.adding && editor.lights.length === 0
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: "No lights in this scene. Add some below."
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }

                Repeater {
                    model: editor.adding ? [] : editor.lights
                    delegate: ColumnLayout {
                        id: row
                        required property var modelData
                        required property int index
                        readonly property var l: modelData
                        readonly property bool colourOpen: editor.openLight === index
                        Layout.fillWidth: true
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            spacing: 12
                            // Tap the swatch for colour and white.
                            AbstractButton {
                                implicitWidth: 36
                                implicitHeight: 36
                                Accessible.name: "Colour of " + row.l.label
                                onClicked: editor.openLight = row.colourOpen ? -1 : row.index
                                background: Rectangle {
                                    radius: width / 2
                                    color: editor.swatch(row.l)
                                    border.color: row.colourOpen ? Theme.accent : Theme.lineStrong
                                    border.width: row.colourOpen ? 2 : 1
                                }
                            }
                            Column {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    width: parent.width
                                    elide: Text.ElideRight
                                    text: row.l.label || row.l.serial
                                    color: Theme.text
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.sizeBody
                                }
                                Text {
                                    width: parent.width
                                    elide: Text.ElideRight
                                    text: (row.l.room || "No room") + (row.l.online ? "" : " · not here now")
                                    color: row.l.online ? Theme.muted : Theme.warn
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.sizeMeta
                                }
                            }
                            GlowSwitch {
                                checked: row.l.powered
                                onClicked: editor.set(row.index, "powered", !row.l.powered)
                                Accessible.name: row.l.label + (row.l.powered ? " on in this scene" : " off in this scene")
                            }
                            LumenButton {
                                kind: "ghost"
                                text: "✕"
                                implicitWidth: 40
                                leftPadding: 0
                                rightPadding: 0
                                onClicked: editor.removeLight(row.index)
                                Accessible.name: "Take " + row.l.label + " out of the scene"
                            }
                        }

                        // Brightness, always there.
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 48
                            spacing: 10
                            opacity: row.l.powered ? 1 : 0.45
                            LumenSlider {
                                Layout.fillWidth: true
                                target: row.l.brightness
                                onCommit: v => editor.set(row.index, "brightness", v)
                                Accessible.name: "Brightness of " + row.l.label
                            }
                            Text {
                                Layout.preferredWidth: 44
                                horizontalAlignment: Text.AlignRight
                                text: Math.round(row.l.brightness * 100) + "%"
                                color: Theme.muted
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeSmall
                                font.features: { "tnum": 1 }
                            }
                        }

                        // Colour and white, when opened.
                        RowLayout {
                            visible: row.colourOpen
                            Layout.fillWidth: true
                            Layout.leftMargin: 48
                            spacing: 20
                            ColorWheel {
                                Layout.preferredWidth: editor.narrow ? 170 : 200
                                Layout.preferredHeight: Layout.preferredWidth
                                hue: row.l.hue
                                saturation: row.l.saturation
                                dotColor: editor.swatch(row.l)
                                onCommit: (h, s) => {
                                    editor.set(row.index, "hue", h)
                                    editor.set(row.index, "saturation", s)
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Text {
                                    text: "WHITE · " + row.l.kelvin + " K"
                                    color: Theme.muted
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.sizeEyebrow
                                    font.letterSpacing: 1.2
                                }
                                LumenSlider {
                                    Layout.fillWidth: true
                                    target: (row.l.kelvin - 1500) / 7500
                                    trackColor: editor.kelvinColor(row.l.kelvin)
                                    onCommit: v => {
                                        editor.set(row.index, "kelvin", Math.round((1500 + v * 7500) / 50) * 50)
                                        editor.set(row.index, "saturation", 0)
                                    }
                                    Accessible.name: "White temperature of " + row.l.label
                                }
                                Text {
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                    text: "The wheel picks a colour; the slider a white (from warm 1500 K to cool 9000 K)."
                                    color: Theme.faint
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.sizeMeta
                                }
                            }
                        }

                        Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; height: 1; color: Theme.line }
                    }
                }

                // Adding lights: any room's, those already in the scene left as they are.
                LightPicker {
                    id: picker
                    visible: editor.adding
                    Layout.fillWidth: true
                }
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.line }

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            spacing: 10
            LumenButton {
                visible: !editor.adding
                text: "Add lights"
                onClicked: { picker.selected = []; editor.adding = true }
            }
            LumenButton {
                visible: !editor.adding
                text: "Try on the lights"
                enabled: editor.lights.length > 0
                onClicked: App.scenes.preview(editor.lights, editor.fadeMs)
            }
            LumenButton {
                visible: editor.adding
                kind: "primary"
                text: picker.selected.length > 0 ? "Add " + picker.selected.length : "Add"
                enabled: picker.selected.length > 0
                onClicked: editor.addPicked()
            }
            LumenButton {
                visible: editor.adding
                kind: "ghost"
                text: "Back"
                onClicked: { editor.adding = false; picker.selected = [] }
            }
            Item { Layout.fillWidth: true }
            LumenButton {
                visible: !editor.adding
                kind: "ghost"
                text: "Cancel"
                onClicked: editor.close()
            }
            LumenButton {
                visible: !editor.adding
                kind: "primary"
                text: "Save"
                enabled: App.scenes.canSave
                onClicked: {
                    if (App.scenes.save(editor.sceneId, nameField.text, editor.fadeMs, editor.lights))
                        editor.close()
                }
            }
        }
    }
}
