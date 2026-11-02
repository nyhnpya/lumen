pragma Singleton
import QtQuick

// The C++ backends, set by main.cpp before Main loads, so views don't have to pass them down.
QtObject {
    property var config      // Config: every tunable value, edited on the Settings screen
    property var manager     // DeviceManager
    property var devices     // DeviceListModel
    property var rooms       // RoomListModel
    property var packetLog   // PacketLog: every message sent and received, for the Workbench
    property var discovery   // Discovery: broadcast scans and subnet sweeps
    property var wifi        // WifiScanner: setup networks of lights not yet on Wi-Fi
    property var gateway     // AttGateway: which network each light reaches the gateway through
    property var setupCodes  // SetupCodes: HomeKit/Matter codes, kept in the Keychain
    property var setup       // SetupSession: working with a light through its setup network
    property var scenes      // SceneStore: captured scenes, applied over the LAN
    property var cloud       // LifxCloud: the LIFX account's lights and scenes

    // How a device is connected, from the gateway; "" when unknown.
    function network(d) { return gateway ? (gateway.revision, gateway.describe(d.address, d.serial)) : "" }

    // One-line state for a device, as shown under its name.
    function describe(d) {
        if (d.lastFailure)
            return d.lastFailure
        if (!d.online)
            return "Not responding · last seen " + Qt.formatTime(d.lastSeen, "h:mm ap")
        if (d.powerPending)
            return d.targetPowered ? "Turning on…" : "Turning off…"
        if (!d.powered)
            return "Off"
        return Math.round(d.brightness * 100) + "% · " + (d.saturation > 0.05 ? Math.round(d.hue) + "°" : d.kelvin + "K")
    }
}
