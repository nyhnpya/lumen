import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// The light Lumen is working with through its setup network: progress, blink and switch it once
// found, then the Wi-Fi it should join, and a step log.
ColumnLayout {
    id: wizard

    readonly property var s: App.setup
    readonly property var light: s.device
    readonly property var securities: [
        { name: "WPA2 Personal", value: 5 },
        { name: "WPA2/WPA mixed", value: 7 },
        { name: "WPA Personal", value: 4 },
    ]

    visible: s.state !== "idle"
    spacing: 14

    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        BusyIndicator {
            visible: wizard.s.busy
            running: visible
            implicitWidth: 22
            implicitHeight: 22
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: wizard.s.message
            color: wizard.s.state === "failed" ? Theme.crit : wizard.s.state === "done" ? Theme.ok : Theme.text
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeBody
            font.weight: Font.DemiBold
        }
    }

    // Found: identify it, then choose its Wi-Fi.
    ColumnLayout {
        Layout.fillWidth: true
        visible: wizard.s.state === "connected" && !!wizard.light
        spacing: 14

        RowLayout {
            spacing: 10
            Orb {
                implicitWidth: 30
                implicitHeight: 30
                color: wizard.light ? wizard.light.color : Theme.unlit
                lit: !!wizard.light && wizard.light.powered
                brightness: wizard.light ? wizard.light.brightness : 0
            }
            Text {
                text: wizard.light ? (wizard.light.productName || "LIFX light") + " · " + wizard.light.serial : ""
                color: Theme.text
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
            }
            Item { Layout.fillWidth: true }
            LumenButton { text: "Blink"; onClicked: App.manager.identify(wizard.light.serial) }
            GlowSwitch {
                checked: wizard.light ? wizard.light.targetPowered : false
                pending: wizard.light ? wizard.light.powerPending : false
                onClicked: App.manager.setPower(wizard.light.serial, !wizard.light.targetPowered)
                Accessible.name: "Power"
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 12
            rowSpacing: 10

            FieldLabel { text: "Wi-Fi network"; Layout.alignment: Qt.AlignTop; topPadding: 8 }
            NetworkPicker {
                id: network
                Layout.fillWidth: true
                preferred: wizard.s.homeNetwork
                // Follow the network's own security unless the user picks one.
                onSuggestedSecurityChanged: {
                    const i = wizard.securities.findIndex(x => x.value === suggestedSecurity)
                    if (i >= 0)
                        security.currentIndex = i
                }
            }
            FieldLabel { text: "Password" }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    LumenField {
                        id: password
                        Layout.fillWidth: true
                        echoMode: showPassword.checked ? TextInput.Normal : TextInput.Password
                        placeholderText: "Leave empty for an open network"
                    }
                    Chip { id: showPassword; text: "Show"; checkable: true; selected: checked }
                }
                RowLayout {
                    Layout.fillWidth: true
                    LumenButton {
                        id: useSaved
                        property bool asking: false
                        kind: "ghost"
                        text: asking ? "Waiting for macOS…" : "Use this Mac's saved password"
                        enabled: !asking && network.ssid.length > 0
                        onClicked: { asking = true; savedError.text = ""; wizard.s.fetchSavedPassword(network.ssid) }
                    }
                    Text {
                        id: savedError
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        color: Theme.crit
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                }
                Connections {
                    target: wizard.s
                    function onSavedPassword(ssid, value, error) {
                        useSaved.asking = false
                        if (ssid !== network.ssid)
                            return
                        if (value)
                            password.text = value
                        savedError.text = error
                    }
                }
            }
            FieldLabel { text: "Security" }
            LumenCombo {
                id: security
                Layout.fillWidth: true
                enabled: password.text.length > 0
                model: wizard.securities
                textRole: "name"
                valueRole: "value"
            }
            FieldLabel { text: "Name" }
            LumenField {
                id: label
                Layout.fillWidth: true
                maximumLength: 32
                placeholderText: "Optional, e.g. Office Lamp"
            }
            FieldLabel { text: "Room"; Layout.alignment: Qt.AlignTop; topPadding: 8 }
            RoomPicker { id: room; Layout.fillWidth: true }
        }

        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Lumen Home sends these details to the light, then puts this computer back on “"
                  + (wizard.s.homeNetwork || "your Wi-Fi") + "” and waits for the light to appear there."
                  + " The password is used once and not stored."
            color: Theme.faint
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }

        RowLayout {
            spacing: 8
            LumenButton {
                kind: "primary"
                text: "Set up on Wi-Fi"
                enabled: network.ssid.length > 0
                onClicked: {
                    wizard.s.sendWifi(network.ssid, password.text, password.text ? security.currentValue : 1,
                                      label.text, room.groupId, room.groupLabel)
                    password.text = ""
                }
            }
            LumenButton { kind: "ghost"; text: "Leave without setting up"; onClicked: wizard.s.leave() }
        }
    }

    RowLayout {
        visible: wizard.s.state === "done" || wizard.s.state === "failed"
        spacing: 8
        LumenButton { text: "OK"; onClicked: wizard.s.reset() }
        LumenButton {
            visible: wizard.s.state === "failed" && App.setup.currentNetwork() !== wizard.s.homeNetwork
                     && wizard.s.homeNetwork !== ""
            kind: "ghost"
            text: "Rejoin “" + wizard.s.homeNetwork + "”"
            onClicked: wizard.s.leave()
        }
    }

    // What happened, step by step, including the light's own messages. Selectable, copyable, and
    // also saved to a file.
    RowLayout {
        Layout.fillWidth: true
        visible: wizard.s.log.length > 0
        Text {
            Layout.fillWidth: true
            text: "STEP LOG"
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeEyebrow
            font.weight: Font.Medium
            font.letterSpacing: 1.4
        }
        CopyButton { content: wizard.s.logText; label: "Copy log" }
        LumenButton {
            kind: "ghost"
            visible: Qt.platform.os !== "ios"   // the iPad has no folders to show
            text: "Show log file"
            onClicked: Qt.openUrlExternally("file://" + wizard.s.logFile.substring(0, wizard.s.logFile.lastIndexOf("/")))
        }
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 220
        visible: wizard.s.log.length > 0
        radius: Theme.radiusMd
        color: "#07080c"
        border.color: Theme.line
        ScrollView {
            id: stepScroll
            anchors.fill: parent
            anchors.margins: 6
            TextArea {
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                text: wizard.s.logText
                color: Theme.muted
                selectionColor: Theme.alpha(Theme.accent, 0.4)
                font.family: Theme.fontMono
                font.pixelSize: 11
                background: null
                TouchSelection {}
                // Keep the newest line in view as the log grows.
                onTextChanged: Qt.callLater(() => { cursorPosition = length })
            }
        }
    }

    component FieldLabel: Text {
        Layout.preferredWidth: 110
        color: Theme.muted
        font.family: Theme.fontBody
        font.pixelSize: Theme.sizeSmall
    }
}
