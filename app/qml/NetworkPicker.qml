import QtQuick
import QtQuick.Layouts
import LumenApp

// Choose the Wi-Fi network a light should join: networks in range (strongest first, with signal
// and bands; ones a LIFX light can't use are marked), or "Other network…" to type a hidden one.
// Read `ssid`, `suggestedSecurity` (lifx::WifiSecurity, 0 if unknown) and `problem`.
ColumnLayout {
    id: picker

    property string preferred                 // selected when it's in range, e.g. this Mac's network
    readonly property var networks: App.setup.networks
    readonly property bool other: combo.currentIndex === networks.length
    readonly property var chosen: other ? null : networks[combo.currentIndex]
    readonly property string ssid: other ? typed.text.trim() : chosen ? chosen.ssid : ""
    readonly property int suggestedSecurity: chosen ? chosen.security : 0
    readonly property string problem: chosen ? chosen.problem : ""

    spacing: 6

    RowLayout {
        Layout.fillWidth: true
        LumenCombo {
            id: combo
            Layout.fillWidth: true
            model: picker.networks.map(n => ({ label: n.ssid + "   " + n.rssi + " dBm · " + n.bands + (n.problem ? " · can't use" : "") }))
                       .concat([{ label: "Other network…" }])
            textRole: "label"
            Accessible.name: "Wi-Fi network"
            // Pick the preferred network once the scan arrives, unless the user already chose.
            property bool userChose: false
            onActivated: userChose = true
            onModelChanged: if (!userChose) {
                const i = picker.networks.findIndex(n => n.ssid === picker.preferred)
                currentIndex = i >= 0 ? i : 0
            }
        }
        LumenButton {
            kind: "ghost"
            text: App.setup.scanningNetworks ? "Scanning…" : "Rescan"
            enabled: !App.setup.scanningNetworks
            onClicked: App.setup.scanNetworks()
        }
    }
    LumenField {
        id: typed
        Layout.fillWidth: true
        visible: picker.other
        maximumLength: 32
        placeholderText: "Network name (for a hidden network)"
    }
    Text {
        Layout.fillWidth: true
        visible: picker.problem !== "" || (picker.networks.length === 0 && !App.setup.scanningNetworks)
        wrapMode: Text.Wrap
        text: picker.problem || "No networks found yet. Rescan, or choose Other network."
        color: picker.problem ? Theme.warn : Theme.muted
        font.family: Theme.fontBody
        font.pixelSize: Theme.sizeSmall
    }
}
