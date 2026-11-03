import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// One device in engineering detail: its raw reported state, identity, and LAN actions.
Panel {
    id: inspector

    required property var device
    readonly property var d: device

    // Uptime ticks along between reports.
    property date now: new Date()
    Timer { interval: 1000; running: inspector.visible; repeat: true; onTriggered: inspector.now = new Date() }

    function duration(ms) {
        const s = Math.floor(ms / 1000), d = Math.floor(s / 86400), h = Math.floor(s % 86400 / 3600), m = Math.floor(s % 3600 / 60)
        return d ? d + "d " + h + "h" : h ? h + "h " + m + "m" : m + "m " + (s % 60) + "s"
    }
    function shortId(id) { return id && id.length > 8 ? id.slice(0, 4) + "…" + id.slice(-4) : (id || "—") }

    // Which action is waiting for input: "", "rename", "move" or "reboot".
    property string mode: ""
    onDeviceChanged: mode = ""

    ColumnLayout {
        width: parent.width
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            Column {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    width: parent.width
                    elide: Text.ElideRight
                    text: inspector.d.label || inspector.d.serial
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: Theme.sizeH2
                    font.weight: Font.DemiBold
                }
                Text {
                    width: parent.width
                    elide: Text.ElideRight
                    text: [inspector.d.group, inspector.d.productName ? inspector.d.productName + " (product " + inspector.d.productId + ")" : ""]
                          .filter(s => s).join(" · ")
                    color: Theme.faint
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeMeta
                }
            }
            Pill {
                text: inspector.d.online ? "Responding" : inspector.d.remembered ? "Not seen since start" : "No reply"
                tone: inspector.d.online ? Theme.ok : inspector.d.remembered ? Theme.muted : Theme.crit
            }
        }

        Column {
            Layout.fillWidth: true
            spacing: 10
            SectionLabel { text: "Live state · LightState (107)" }
            Grid {
                width: parent.width
                columns: 4
                spacing: 8
                Repeater {
                    // Raw 16-bit words as the bulb reports them, plus power.
                    model: [["Hue", Math.round(inspector.d.hue / 360 * 65535)],
                            ["Sat", Math.round(inspector.d.saturation * 65535)],
                            ["Bri", Math.round(inspector.d.brightness * 65535)],
                            ["Kelvin", inspector.d.kelvin]]
                    delegate: Rectangle {
                        required property var modelData
                        width: (parent.width - 24) / 4
                        height: 50
                        radius: Theme.radiusSm
                        color: Theme.raised
                        Column {
                            x: 10
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2
                            Text {
                                text: parent.parent.modelData[0].toUpperCase()
                                color: Theme.faint
                                font.family: Theme.fontBody
                                font.pixelSize: 10
                                font.letterSpacing: 1
                            }
                            Text {
                                text: parent.parent.modelData[1]
                                color: Theme.text
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.sizeSmall
                                font.weight: Font.Medium
                            }
                        }
                    }
                }
            }
        }

        // Identity and network details.
        Column {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [
                    ["Power", (inspector.d.powered ? "On" : "Off") + (inspector.d.powerPending ? " → " + (inspector.d.targetPowered ? "on" : "off") + " pending" : "")],
                    ["Serial / MAC", inspector.d.serial],
                    ["IP / port", inspector.d.address + ":" + inspector.d.port],
                    ["Network", App.network(inspector.d) || "—"],
                    ["LIFX Cloud", ({ linked: "Linked to your account", offline: "In your account, but the cloud can't reach it",
                                      missing: "Not in your LIFX account: Alexa and the LIFX app can't see it" })
                                   [(App.cloud.revision, App.cloud.status(inspector.d.serial))] || "—"],
                    ["Host firmware", (inspector.d.firmware || "—")
                        + (inspector.d.firmwareBuild && !isNaN(inspector.d.firmwareBuild) ? " (build " + Qt.formatDate(inspector.d.firmwareBuild, "yyyy-MM-dd") + ")" : "")
                        + (inspector.d.firmwareBehind ? " · " + inspector.d.newestFirmware + " seen here" : "")],
                    ["Wi-Fi signal", inspector.d.rssi ? inspector.d.rssi + " dBm" : "—"],
                    ["Uptime", inspector.d.uptimeMs >= 0
                        ? inspector.duration(inspector.d.uptimeMs + (inspector.now - inspector.d.uptimeSampledAt)) : "—"],
                    ["Location", (inspector.d.location || "—") + " · " + inspector.shortId(inspector.d.locationId)],
                    ["Group", (inspector.d.group || "—") + " · " + inspector.shortId(inspector.d.groupId)],
                    ["Last seen", Qt.formatTime(inspector.d.lastSeen, "h:mm:ss ap")],
                ]
                delegate: Item {
                    required property var modelData
                    width: parent.width
                    height: Math.max(keyText.implicitHeight, valueText.implicitHeight)
                    Text {
                        id: keyText
                        text: parent.modelData[0]
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                    Text {
                        id: valueText
                        anchors.right: parent.right
                        width: parent.width - 120
                        horizontalAlignment: Text.AlignRight
                        wrapMode: Text.WrapAnywhere
                        text: parent.modelData[1]
                        color: Theme.text
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.sizeMeta
                    }
                }
            }
        }

        Column {
            Layout.fillWidth: true
            spacing: 6
            SectionLabel { text: "Setup code" }
            SetupCodeRow { width: parent.width; light: inspector.d.serial }
        }

        Text {
            visible: !!inspector.d.lastFailure
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: inspector.d.lastFailure
            color: Theme.crit
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }

        Flow {
            Layout.fillWidth: true
            spacing: 8
            visible: inspector.mode === ""
            LumenButton { text: "Identify (blink)"; enabled: inspector.d.online; onClicked: App.manager.identify(inspector.d.serial) }
            LumenButton { text: "Rename"; onClicked: { inspector.mode = "rename"; nameField.text = inspector.d.label; nameField.forceActiveFocus() } }
            LumenButton { text: "Move to room"; onClicked: inspector.mode = "move" }
            LumenButton { text: "Refresh"; onClicked: App.manager.refresh(inspector.d.serial) }
            LumenButton { kind: "danger"; text: "Reboot"; enabled: inspector.d.online; onClicked: inspector.mode = "reboot" }
        }

        // Rename: writes the label into the bulb, so every app sees it.
        RowLayout {
            Layout.fillWidth: true
            visible: inspector.mode === "rename"
            spacing: 8
            LumenField {
                id: nameField
                Layout.fillWidth: true
                maximumLength: 32
                placeholderText: "New name"
                onAccepted: saveName.clicked()
                Keys.onEscapePressed: inspector.mode = ""
            }
            LumenButton {
                id: saveName
                kind: "primary"
                text: "Save"
                enabled: nameField.text.trim().length > 0 && nameField.text.trim() !== inspector.d.label
                onClicked: { App.manager.setLabel(inspector.d.serial, nameField.text.trim()); inspector.mode = "" }
            }
            LumenButton { kind: "ghost"; text: "Cancel"; onClicked: inspector.mode = "" }
        }

        // Move: joins an existing room (LIFX group).
        RowLayout {
            Layout.fillWidth: true
            visible: inspector.mode === "move"
            spacing: 8
            RoomPicker {
                id: roomPicker
                Layout.fillWidth: true
                allowNone: false
                exclude: inspector.d.groupId
            }
            LumenButton {
                Layout.alignment: Qt.AlignTop
                kind: "primary"
                text: "Move"
                enabled: roomPicker.groupId !== "" && roomPicker.groupId !== inspector.d.groupId
                onClicked: {
                    App.manager.setGroup(inspector.d.serial, roomPicker.groupId, roomPicker.groupLabel)
                    inspector.mode = ""
                }
            }
            LumenButton { kind: "ghost"; text: "Cancel"; onClicked: inspector.mode = "" }
        }

        // Reboot needs a second click.
        Flow {
            Layout.fillWidth: true
            visible: inspector.mode === "reboot"
            spacing: 8
            Text {
                height: 34
                verticalAlignment: Text.AlignVCenter
                text: "Reboot " + (inspector.d.label || "this light") + "? It will be dark for about 5 seconds."
                color: Theme.warn
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
            }
            LumenButton { kind: "danger"; text: "Reboot"; onClicked: { App.manager.reboot(inspector.d.serial); inspector.mode = "" } }
            LumenButton { kind: "ghost"; text: "Cancel"; onClicked: inspector.mode = "" }
        }

        Text {
            visible: inspector.d.groupPending
            text: "Moving…"
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }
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
