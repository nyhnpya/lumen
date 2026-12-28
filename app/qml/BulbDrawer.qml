import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Controls for one light (colour wheel, brightness, white temperature, presets, its details, and
// copying it to other lights), or for several at once: a room or the whole house. Slides in from
// the right, or up from the bottom on narrow screens.
Drawer {
    id: drawer

    property var device: null        // one light
    property var lights: []          // or several, when `device` is null
    property string groupTitle
    property bool narrow: false
    signal openInWorkbench(var device)

    function openLight(light) { lights = []; device = light; open() }
    function openGroup(title, list) { device = null; groupTitle = title; lights = list; open() }

    edge: narrow ? Qt.BottomEdge : Qt.RightEdge
    width: narrow ? parent.width : Math.min(400, parent.width)
    height: narrow ? parent.height * 0.86 : parent.height
    dim: true
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.35) }

    background: Rectangle {
        color: Theme.alpha(Theme.surface, 0.94)
        radius: drawer.narrow ? Theme.radiusLg : 0
        Rectangle {
            // Left (or top) hairline
            width: drawer.narrow ? parent.width : 1
            height: drawer.narrow ? 1 : parent.height
            color: Theme.lineStrong
        }
    }

    readonly property bool group: !device && lights.length > 0
    readonly property var online: group ? lights.filter(l => l.online) : []
    // The light the controls start from: the one light, or in a group the first that's on.
    readonly property var d: device ? device : group ? (online.find(l => l.targetPowered) || online[0] || lights[0]) : null
    readonly property var serials: device ? [device.serial] : online.map(l => l.serial)
    readonly property int onCount: group ? online.filter(l => l.targetPowered).length : 0
    // What brightness, colour and white change: in a group, only the lights that are on (5 of a
    // room's 11 on stay 5); with none on, all of them, switched on.
    readonly property var adjusted: device ? [device.serial]
                                           : onCount > 0 ? online.filter(l => l.targetPowered).map(l => l.serial) : serials
    readonly property bool anyOn: device ? device.targetPowered : onCount > 0
    readonly property bool hasColor: group ? online.some(l => l.supportsColor) : !!d && d.supportsColor
    readonly property int kMin: group ? Math.min(...online.map(l => l.kelvinMin || 1500), 9000) : d ? d.kelvinMin : 1500
    readonly property int kMax: group ? Math.max(...online.map(l => l.kelvinMax || 9000), 1500) : d ? d.kelvinMax : 9000
    readonly property bool whiteRange: !!d && kMax > kMin

    // Changing anything on an off light turns it on, as the mockup does. In a group with some on,
    // only those change, so none is off.
    function ensureOn() {
        const off = (device ? [device] : online).filter(l => adjusted.includes(l.serial) && !l.targetPowered).map(l => l.serial)
        if (off.length)
            App.manager.setPowerFor(off, true)
    }

    Flickable {
        anchors.fill: parent
        contentHeight: content.implicitHeight + 48
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: content
            visible: drawer.d !== null
            x: 24
            y: 24
            width: parent.width - 48
            spacing: 22

            RowLayout {
                Layout.fillWidth: true
                Column {
                    Layout.fillWidth: true
                    spacing: 2
                    // The name; tap it (or the pencil) to rename. The new name is written into the
                    // light, so every app sees it.
                    Text {
                        visible: drawer.group
                        width: parent.width
                        elide: Text.ElideRight
                        text: drawer.groupTitle
                        color: Theme.text
                        font.family: Theme.fontDisplay
                        font.pixelSize: Theme.sizeH2
                        font.weight: Font.DemiBold
                    }
                    Item {
                        id: nameBox
                        visible: !drawer.group
                        width: parent.width
                        height: editingName ? nameField.implicitHeight : nameText.implicitHeight
                        property bool editingName: false
                        Connections { target: drawer; function onDeviceChanged() { nameBox.editingName = false } }

                        Row {
                            visible: !nameBox.editingName
                            width: parent.width
                            spacing: 6
                            Text {
                                id: nameText
                                width: Math.min(implicitWidth, parent.width - pencil.width - 6)
                                elide: Text.ElideRight
                                text: drawer.d ? (drawer.d.label || drawer.d.serial) : ""
                                color: Theme.text
                                font.family: Theme.fontDisplay
                                font.pixelSize: Theme.sizeH2
                                font.weight: Font.DemiBold
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.IBeamCursor
                                    onClicked: pencil.clicked()
                                }
                            }
                            Icon {
                                id: pencilIcon
                                anchors.verticalCenter: parent.verticalCenter
                                size: 16
                                path: "M4 20h4L19 9l-4-4L4 16zM14 6l4 4"
                                color: pencil.hovered ? Theme.text : Theme.muted
                                AbstractButton {
                                    id: pencil
                                    anchors.fill: parent
                                    anchors.margins: -6
                                    Accessible.name: "Rename"
                                    onClicked: {
                                        nameField.text = drawer.d.label
                                        nameBox.editingName = true
                                        nameField.forceActiveFocus()
                                        nameField.selectAll()
                                    }
                                }
                            }
                        }
                        LumenField {
                            id: nameField
                            visible: nameBox.editingName
                            width: parent.width
                            maximumLength: 32
                            placeholderText: "Name"
                            // Enter saves, Esc cancels; leaving the field saves too.
                            function finish(save) {
                                const name = text.trim()
                                if (save && drawer.d && name && name !== drawer.d.label)
                                    App.manager.setLabel(drawer.d.serial, name)
                                nameBox.editingName = false
                            }
                            onAccepted: finish(true)
                            onActiveFocusChanged: if (!activeFocus && visible) finish(true)
                            Keys.onEscapePressed: finish(false)
                        }
                    }
                    Text {
                        width: parent.width
                        elide: Text.ElideRight
                        text: drawer.group
                              ? drawer.lights.length + (drawer.lights.length === 1 ? " light" : " lights") + " · " + drawer.onCount + " on"
                                + (drawer.online.length < drawer.lights.length ? " · " + (drawer.lights.length - drawer.online.length) + " not responding" : "")
                              : drawer.d ? [drawer.d.group, drawer.d.productName].filter(s => s).join(" · ") : ""
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                }
                GlowSwitch {
                    checked: drawer.anyOn
                    pending: drawer.device ? drawer.device.powerPending : drawer.online.some(l => l.powerPending)
                    enabled: drawer.serials.length > 0 && (!drawer.device || drawer.device.online)
                    onClicked: App.manager.setPowerFor(drawer.serials, !drawer.anyOn)
                    Accessible.name: drawer.group ? "Power for all" : "Power"
                }
                LumenButton {
                    kind: "ghost"
                    text: "×"
                    font.pixelSize: 20
                    implicitWidth: 36
                    leftPadding: 0
                    rightPadding: 0
                    onClicked: drawer.close()
                    Accessible.name: "Close"
                }
            }

            Text {
                visible: !drawer.group && !!drawer.d && !drawer.d.remembered && (!!drawer.d.lastFailure || !drawer.d.online)
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: drawer.d ? App.describe(drawer.d) : ""
                color: Theme.crit
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
            }

            // Remembered from an earlier run and not heard from since: explain, and offer to forget it.
            ColumnLayout {
                visible: !drawer.group && !!drawer.d && drawer.d.remembered
                Layout.fillWidth: true
                spacing: 10
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: "Lumen Home remembers this light, but it hasn't answered since Lumen Home started"
                          + (drawer.d && drawer.d.lastSeen.getTime() ? " (last seen " + App.seen(drawer.d.lastSeen) + ")" : "")
                          + ". It's most likely switched off at the wall, and will show up again when it has power. "
                          + "Below is how it looked then."
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                    lineHeight: 1.2
                }
                LumenButton {
                    kind: "ghost"
                    text: "Forget this light"
                    onClicked: {
                        const serial = drawer.d.serial
                        drawer.close()
                        App.manager.forget(serial)
                    }
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: "For a light you've removed or replaced. If it answers again, Lumen Home adds it back."
                }
            }

            ColorWheel {
                visible: drawer.hasColor
                Layout.alignment: Qt.AlignHCenter
                hue: drawer.d ? drawer.d.targetHue : 0
                saturation: drawer.d ? drawer.d.targetSaturation : 0
                dotColor: drawer.d ? drawer.d.color : "white"
                onPreview: (h, s) => { drawer.ensureOn(); App.manager.setHueSaturationFor(drawer.adjusted, h, s, true) }
                onCommit: (h, s) => App.manager.setHueSaturationFor(drawer.adjusted, h, s, false)
            }

            Text {
                visible: !!drawer.d && !drawer.hasColor && !drawer.group
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: drawer.d ? (drawer.whiteRange
                                  ? "This bulb is white only, " + drawer.d.kelvinMin + "–" + drawer.d.kelvinMax + "K."
                                  : "This bulb is white only, fixed at " + drawer.d.kelvinMin + "K. Brightness is the only control.")
                               : ""
                color: Theme.faint
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeMeta
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 3
                columnSpacing: 12
                rowSpacing: 14

                ControlLabel { text: "Brightness" }
                LumenSlider {
                    id: brightness
                    Layout.fillWidth: true
                    from: 0.01
                    to: 1
                    target: drawer.d ? drawer.d.targetBrightness : 0
                    onPreview: v => { drawer.ensureOn(); App.manager.setBrightnessFor(drawer.adjusted, v, true) }
                    onCommit: v => App.manager.setBrightnessFor(drawer.adjusted, v, false)
                    Accessible.name: "Brightness"
                }
                ControlValue { text: Math.round(brightness.value * 100) + "%" }

                ControlLabel { text: "White temp"; visible: drawer.whiteRange }
                LumenSlider {
                    id: kelvin
                    visible: drawer.whiteRange
                    Layout.fillWidth: true
                    from: drawer.kMin
                    to: drawer.kMax
                    stepSize: 50
                    trackColor: "#ffd2a1"
                    target: drawer.d ? drawer.d.targetKelvin : 3500
                    onPreview: v => { drawer.ensureOn(); App.manager.setWhiteFor(drawer.adjusted, v, true) }
                    onCommit: v => App.manager.setWhiteFor(drawer.adjusted, v, false)
                    Accessible.name: "White temperature"
                }
                ControlValue { text: Math.round(kelvin.value) + "K"; visible: drawer.whiteRange }
            }

            Column {
                visible: drawer.whiteRange
                Layout.fillWidth: true
                spacing: 10
                SectionLabel { text: "Whites" }
                Flow {
                    width: parent.width
                    spacing: 8
                    Repeater {
                        model: [[2200, "Candle", "#ff9d3f"], [2700, "Warm", "#ffb469"], [3500, "Neutral", "#ffc98f"],
                                [5000, "Cool", "#ffe4ce"], [6500, "Daylight", "#fff9fd"]]
                        delegate: Chip {
                            required property var modelData
                            visible: modelData[0] >= drawer.kMin && modelData[0] <= drawer.kMax
                            text: modelData[1] + " " + modelData[0] + "K"
                            swatch: modelData[2]
                            selected: drawer.d && drawer.d.targetSaturation < 0.05 && Math.abs(drawer.d.targetKelvin - modelData[0]) < 50
                            onClicked: { drawer.ensureOn(); App.manager.setWhiteFor(drawer.adjusted, modelData[0], false) }
                        }
                    }
                }
            }

            // Copy this light's look onto others.
            Column {
                visible: !drawer.group && !!drawer.d
                Layout.fillWidth: true
                spacing: 10
                SectionLabel { text: "Copy to other lights" }
                LightPicker {
                    id: copyTargets
                    width: parent.width
                    exclude: drawer.d ? drawer.d.serial : ""
                    Connections { target: drawer; function onDeviceChanged() { copyTargets.selected = [] } }
                }
                Row {
                    spacing: 8
                    LumenButton {
                        kind: "primary"
                        text: copyTargets.selected.length
                              ? "Copy to " + copyTargets.selected.length + (copyTargets.selected.length === 1 ? " light" : " lights")
                              : "Copy"
                        enabled: copyTargets.selected.length > 0
                        onClicked: {
                            App.manager.copyLight(drawer.d.serial, copyTargets.selected)
                            copyTargets.selected = []
                        }
                    }
                    LumenButton {
                        kind: "ghost"
                        visible: copyTargets.selected.length > 0
                        text: "Clear"
                        onClicked: copyTargets.selected = []
                    }
                }
            }

            Column {
                visible: !drawer.group
                Layout.fillWidth: true
                spacing: 10
                SectionLabel { text: "Device" }
                Column {
                    width: parent.width
                    spacing: 6
                    Repeater {
                        model: drawer.d ? [["IP", drawer.d.address], ["MAC", drawer.d.serial],
                                           ["Firmware", drawer.d.firmware || "—"],
                                           ["Signal", drawer.d.rssi ? drawer.d.rssi + " dBm" : "—"]] : []
                        delegate: Item {
                            required property var modelData
                            width: parent.width
                            height: 20
                            Text {
                                text: parent.modelData[0]
                                color: Theme.muted
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeSmall
                            }
                            Text {
                                anchors.right: parent.right
                                text: parent.modelData[1]
                                color: Theme.text
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.sizeMeta
                            }
                        }
                    }
                }
            }

            LumenButton {
                visible: !drawer.group
                text: "Open in Workbench"
                onClicked: drawer.openInWorkbench(drawer.d)
            }
        }
    }

    component ControlLabel: Text {
        color: Theme.muted
        font.family: Theme.fontBody
        font.pixelSize: Theme.sizeSmall
        Layout.preferredWidth: 80
    }
    component ControlValue: Text {
        color: Theme.text
        font.family: Theme.fontMono
        font.pixelSize: Theme.sizeMeta
        horizontalAlignment: Text.AlignRight
        Layout.preferredWidth: 56
        font.features: { "tnum": 1 }
    }
    component SectionLabel: Text {
        color: Theme.muted
        font.family: Theme.fontBody
        font.pixelSize: Theme.sizeEyebrow
        font.weight: Font.Medium
        font.letterSpacing: 1.4
        font.capitalization: Font.AllUppercase
    }
}
