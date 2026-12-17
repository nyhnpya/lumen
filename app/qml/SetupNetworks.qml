import QtQuick
import QtQuick.Layouts
import LumenApp

// LIFX lights broadcasting their own setup Wi-Fi network: new, reset, or a known light that has lost
// its Wi-Fi settings. `compact` (Home) shows only what was found; otherwise it also shows scan
// status and problems.
Panel {
    id: panel

    property bool compact: false
    readonly property var found: App.wifi.setupNetworks

    visible: !compact || found.length > 0 || App.setup.state !== "idle"
    property string confirming: ""   // setup network awaiting "Connect" confirmation

    ColumnLayout {
        width: parent.width
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: panel.found.length > 0
                      ? (panel.found.length === 1 ? "1 LIGHT" : panel.found.length + " LIGHTS") + " WAITING TO BE SET UP NEARBY"
                      : "LIGHTS WAITING TO BE SET UP"
                color: panel.found.length > 0 ? Theme.accent : Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeEyebrow
                font.weight: Font.Medium
                font.letterSpacing: 1.4
            }
            LumenButton {
                visible: !panel.compact && App.wifi.supported
                text: App.wifi.scanning ? "Scanning…" : "Scan Wi-Fi"
                enabled: !App.wifi.scanning
                onClicked: App.wifi.scan()
            }
        }

        Text {
            visible: !panel.compact
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: !App.wifi.supported
                  ? "Scanning for Wi-Fi networks isn't supported on this platform yet."
                  : "A new or reset LIFX light isn't on your network yet, so nothing on the network can reach it. "
                    + "Instead it broadcasts its own Wi-Fi network, which this scan looks for."
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }

        Text {
            visible: !!App.wifi.error
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: App.wifi.error
            color: Theme.crit
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }

        SetupWizard { Layout.fillWidth: true }

        Repeater {
            model: App.setup.state === "idle" ? panel.found : []
            delegate: ColumnLayout {
                id: entry
                required property var modelData
                Layout.fillWidth: true
                spacing: 4
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Orb {
                    implicitWidth: 22
                    implicitHeight: 22
                    color: Theme.accent
                    lit: false
                }
                Column {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        width: parent.width
                        elide: Text.ElideRight
                        text: modelData.knownLabel
                              ? modelData.knownLabel + " has lost its Wi-Fi settings"
                              : (modelData.product || "LIFX light") + " · …" + modelData.macSuffix.toUpperCase()
                        color: modelData.knownSerial ? Theme.warn : Theme.text
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeBody
                        font.weight: Font.DemiBold
                    }
                    Text {
                        width: parent.width
                        elide: Text.ElideRight
                        text: "Setup network “" + modelData.ssid + "”" + (modelData.knownSerial ? " · " + modelData.knownSerial : "")
                        color: Theme.muted
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.sizeMeta
                    }
                }
                SignalBars { rssi: modelData.rssi }
                LumenButton {
                    visible: App.wifi.supported && panel.confirming === ""
                    text: "Connect"
                    onClicked: panel.confirming = entry.modelData.ssid
                }
            }
            // Joining the light's network takes this computer off yours for a while; say so first.
            Flow {
                Layout.fillWidth: true
                Layout.leftMargin: 34
                visible: panel.confirming === entry.modelData.ssid
                spacing: 8
                Text {
                    width: Math.min(parent.width, 640)
                    wrapMode: Text.Wrap
                    text: "This computer will leave “" + (App.setup.currentNetwork() || "your Wi-Fi")
                          + "” and join the light's network. Until it's back, Lumen Home's other lights stop responding "
                          + "and internet apps pause."
                    color: Theme.warn
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }
                LumenButton {
                    kind: "primary"
                    text: "Connect"
                    onClicked: { App.setup.connectTo(entry.modelData.ssid); panel.confirming = "" }
                }
                LumenButton { kind: "ghost"; text: "Cancel"; onClicked: panel.confirming = "" }
            }
            SetupCodeRow {
                Layout.fillWidth: true
                Layout.leftMargin: 34
                light: modelData.knownSerial || modelData.macSuffix
            }
            }
        }

        Text {
            visible: panel.found.length > 0 && App.setup.state === "idle"
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Connect to a light to blink it, switch it, and put it on your Wi-Fi. No HomeKit code needed."
            color: Theme.faint
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }

        Text {
            visible: !panel.compact && App.wifi.supported && !App.wifi.error
            text: App.wifi.scanning ? "Scanning…"
                : isNaN(App.wifi.lastScan) || !App.wifi.lastScan ? "Not scanned yet."
                : (panel.found.length === 0 ? "None found. " : "") + "Last scanned " + Qt.formatTime(App.wifi.lastScan, "h:mm ap") + "."
            color: Theme.faint
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }
    }
}
