import QtQuick
import LumenApp

// One device: a glowing orb in its live colour, identity details, and a power switch.
Rectangle {
    id: row

    required property var device   // filled from the model's "device" role
    readonly property bool lit: device.online && device.powered
    signal powerToggled(bool on)

    height: 72
    radius: Theme.radiusMd
    color: Theme.surface
    border.color: Theme.line

    // The bulb's light spilling across the row, stronger when brighter.
    Rectangle {
        anchors.fill: parent
        radius: parent.radius
        opacity: row.lit ? 0.12 + 0.28 * row.device.brightness : 0
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: row.device ? row.device.color : "transparent" }
            GradientStop { position: 0.6; color: "transparent" }
        }
        Behavior on opacity { NumberAnimation { duration: 500 } }
    }

    Rectangle {
        id: orb
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.leftMargin: 18
        width: 32
        height: 32
        radius: 16
        color: row.lit ? row.device.color : "#2a2e38"
        border.width: row.lit ? 2 : 1
        border.color: row.lit ? Qt.lighter(row.device.color, 1.25) : Theme.lineStrong
        Behavior on color { ColorAnimation { duration: 400 } }
    }

    Column {
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: orb.right
        anchors.leftMargin: 16
        anchors.right: powerSwitch.left
        anchors.rightMargin: 16
        spacing: 2

        Text {
            width: parent.width
            elide: Text.ElideRight
            text: row.device.label || row.device.serial
            color: row.lit ? Theme.text : Theme.muted
            font.pixelSize: 15
            font.weight: Font.DemiBold
        }
        Text {
            width: parent.width
            elide: Text.ElideRight
            color: row.device.online && !row.device.lastFailure ? Theme.muted : Theme.crit
            font.pixelSize: 12
            font.family: "Menlo"
            text: {
                const d = row.device
                if (d.lastFailure)
                    return d.lastFailure + " · still " + (d.powered ? "on" : "off") + " · " + d.address
                if (!d.online)
                    return "Not responding · last seen " + Qt.formatTime(d.lastSeen, "h:mm ap") + " · " + d.address
                const state = !d.powered ? "Off"
                    : Math.round(d.brightness * 100) + "% · "
                      + (d.saturation > 0.05 ? Math.round(d.hue) + "°" : d.kelvin + "K")
                return [state, d.productName, d.address, d.firmware ? "fw " + d.firmware : "",
                        d.rssi ? d.rssi + " dBm" : ""].filter(s => s).join("  ·  ")
            }
        }
    }

    GlowSwitch {
        id: powerSwitch
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: 18
        checked: row.device.targetPowered
        pending: row.device.powerPending
        enabled: row.device.online
        onClicked: row.powerToggled(!row.device.targetPowered)
    }
}
