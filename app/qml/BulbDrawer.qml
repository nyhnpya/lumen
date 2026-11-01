import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Controls for one bulb: colour wheel, brightness, white temperature and presets, and its device
// details. Slides in from the right, or up from the bottom on narrow screens.
Drawer {
    id: drawer

    property var device: null
    property bool narrow: false
    signal openInWorkbench(var device)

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

    readonly property var d: device
    readonly property bool hasColor: d && d.supportsColor
    readonly property bool whiteRange: d && d.kelvinMax > d.kelvinMin

    // Changing anything on an off bulb turns it on, as the mockup does.
    function ensureOn() {
        if (d && !d.targetPowered)
            App.manager.setPower(d.serial, true)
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
                    Item {
                        id: nameBox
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
                        text: drawer.d ? [drawer.d.group, drawer.d.productName].filter(s => s).join(" · ") : ""
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                }
                GlowSwitch {
                    checked: drawer.d ? drawer.d.targetPowered : false
                    pending: drawer.d ? drawer.d.powerPending : false
                    enabled: drawer.d ? drawer.d.online : false
                    onClicked: App.manager.setPower(drawer.d.serial, !drawer.d.targetPowered)
                    Accessible.name: "Power"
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
                visible: drawer.d && (drawer.d.lastFailure || !drawer.d.online)
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: drawer.d ? App.describe(drawer.d) : ""
                color: Theme.crit
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
            }

            ColorWheel {
                visible: drawer.hasColor
                Layout.alignment: Qt.AlignHCenter
                hue: drawer.d ? drawer.d.targetHue : 0
                saturation: drawer.d ? drawer.d.targetSaturation : 0
                dotColor: drawer.d ? drawer.d.color : "white"
                onPreview: (h, s) => { drawer.ensureOn(); App.manager.setHueSaturation(drawer.d.serial, h, s, true) }
                onCommit: (h, s) => App.manager.setHueSaturation(drawer.d.serial, h, s, false)
            }

            Text {
                visible: drawer.d && !drawer.hasColor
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
                    onPreview: v => { drawer.ensureOn(); App.manager.setBrightness(drawer.d.serial, v, true) }
                    onCommit: v => App.manager.setBrightness(drawer.d.serial, v, false)
                    Accessible.name: "Brightness"
                }
                ControlValue { text: Math.round(brightness.value * 100) + "%" }

                ControlLabel { text: "White temp"; visible: drawer.whiteRange }
                LumenSlider {
                    id: kelvin
                    visible: drawer.whiteRange
                    Layout.fillWidth: true
                    from: drawer.d ? drawer.d.kelvinMin : 1500
                    to: drawer.d ? drawer.d.kelvinMax : 9000
                    stepSize: 50
                    trackColor: "#ffd2a1"
                    target: drawer.d ? drawer.d.targetKelvin : 3500
                    onPreview: v => { drawer.ensureOn(); App.manager.setWhite(drawer.d.serial, v, true) }
                    onCommit: v => App.manager.setWhite(drawer.d.serial, v, false)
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
                            visible: drawer.d && modelData[0] >= drawer.d.kelvinMin && modelData[0] <= drawer.d.kelvinMax
                            text: modelData[1] + " " + modelData[0] + "K"
                            swatch: modelData[2]
                            selected: drawer.d && drawer.d.targetSaturation < 0.05 && Math.abs(drawer.d.targetKelvin - modelData[0]) < 50
                            onClicked: { drawer.ensureOn(); App.manager.setWhite(drawer.d.serial, modelData[0], false) }
                        }
                    }
                }
            }

            Column {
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
