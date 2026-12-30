pragma Singleton
import QtQuick

// The C++ backends, set by main.cpp before Main loads, so views don't have to pass them down.
QtObject {
    property var config      // Config: every tunable value, edited on the Settings screen
    property var manager     // DeviceManager
    property var devices     // DeviceListModel
    property var rooms       // RoomListModel
    property var copier      // LookCopier: drag-and-drop copies, one light at a time
    property var packetLog   // PacketLog: every message sent and received, for the Workbench
    property var discovery   // Discovery: broadcast scans and subnet sweeps
    property var wifi        // WifiScanner: setup networks of lights not yet on Wi-Fi
    property var gateway     // AttGateway: which network each light reaches the gateway through
    property var setupCodes  // SetupCodes: HomeKit/Matter codes, kept in the Keychain
    property var setup       // SetupSession: working with a light through its setup network
    property var scenes      // SceneStore: captured scenes, applied over the LAN
    property var cloud       // LifxCloud: the LIFX account's lights and scenes
    property var audit       // Audit: fleet health findings
    property var dock        // Dock: whether Lumen shows in the macOS Dock or runs from the menu bar
    property var hub         // HubLink: Lumen Hub over Nexus DDS (domain, address, status, automations)
    property var location    // HomeLocation: where home is, for sunrise and sunset schedules
    property var activity    // Activity: someone using the app (to go back to Home when no one is)

    // Lumen Hub isn't there (and it isn't still loading): DDS or nothing, so the screens that show the home say
    // so instead of what the hub last reported. Not while engineering (--lan) drives the lights directly.
    readonly property bool hubOffline: hub && manager ? !hub.loading && !manager.viaHub && !manager.lanDirect : false

    // How a device is connected, from the gateway; "" when unknown.
    function network(d) { return gateway ? (gateway.revision, gateway.describe(d.address, d.serial)) : "" }

    // One-line state for a device, as shown under its name.
    function describe(d) {
        if (d.remembered)
            return "Off at the wall?" + (d.lastSeen.getTime() ? " · seen " + seen(d.lastSeen) : "")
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

    // When a light was last heard from: the time today, else the date.
    function seen(when) {
        return when.toDateString() === new Date().toDateString() ? Qt.formatTime(when, "h:mm ap")
                                                                 : Qt.formatDate(when, "MMM d")
    }

    // One-line state for a room, as shown under its name.
    function describeRoom(r) {
        if (r.count > 0 && r.offlineCount === r.count)
            return r.notRespondingCount ? "Not responding" : "Off at the wall?"
        if (r.pendingCount)
            return r.anyTargetOn ? "Turning on…" : "Turning off…"
        const lights = r.count === 1 ? "1 light" : r.count + " lights"
        const missing = (r.notRespondingCount ? " · " + r.notRespondingCount + " not responding" : "")
                      + (r.rememberedCount ? " · " + r.rememberedCount + " without power" : "")
        if (r.onCount === 0)
            return "Off · " + lights + missing
        const on = r.onCount === r.count - r.offlineCount ? (r.offlineCount ? r.onCount + " on" : "All on")
                                                          : r.onCount + " of " + r.count + " on"
        return on + " · " + Math.round(r.brightness * 100) + "%" + missing
    }

    // ---- Schedules -------------------------------------------------------------------------------

    // Whether a schedule acts on a room: it names the room ("lifx-" and the group id), one of the
    // room's lights ("lifx-" and the serial), or nothing at all (every light).
    function scheduleTouchesRoom(s, room) {
        if (s.targets.length === 0)
            return room.assigned
        if (s.targets.includes("lifx-" + room.groupId))
            return true
        return room.devices.some(d => s.targets.includes("lifx-" + d.serial.replace(/:/g, "")))
    }

    // The next thing an enabled schedule will do to a room after `now` (ms), as
    // { at, on, name } or null.
    function nextForRoom(room, now) {
        let next = null
        for (const s of (hub ? hub.schedules : [])) {
            if (!s.enabled || !scheduleTouchesRoom(s, room))
                continue
            // nextOn is the run (on, or off for a schedule that turns lights off); nextOff the
            // turn-off that follows an on.
            const events = [{ at: s.nextOn, on: s.turnOn }, { at: s.nextOff, on: false }]
            for (const e of events) {
                if (e.at > now && (!next || e.at < next.at))
                    next = { at: e.at, on: e.on, name: s.name || "A schedule" }
            }
        }
        return next
    }

    // "today", "tomorrow" or the weekday, and the time: "tomorrow 6:52 AM".
    function whenWords(ms, now) {
        const d = new Date(ms), t = new Date(now)
        const days = Math.round((new Date(d.getFullYear(), d.getMonth(), d.getDate())
                                 - new Date(t.getFullYear(), t.getMonth(), t.getDate())) / 86400000)
        const day = days === 0 ? "today" : days === 1 ? "tomorrow" : Qt.formatDate(d, "dddd")
        return day + " " + Qt.formatTime(d, Qt.locale().timeFormat(Locale.ShortFormat))
    }
}
