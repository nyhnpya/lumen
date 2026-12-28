import QtQuick
import QtQuick.Controls
import LumenApp

// A light group on Lights ("Downstairs"): a card glowing in the colours of its lights that are on,
// its name and how many are on, an On/Off button, and a pencil to change it. The button is a
// switch: On when every light is on; pressed then, all off; otherwise, all on.
// Tapping the card opens the group's brightness and colour.
Item {
    id: card

    required property var group               // { id, name, lights: [serial…] } from App.hub.groups
    // The group's lights, as the app knows them (re-read when lights come or go).
    readonly property var devices: {
        App.rooms.deviceCount
        return App.manager.allDevices().filter(d => card.group.lights.includes(d.serial))
    }
    readonly property var online: devices.filter(d => d.online)
    readonly property int onCount: online.filter(d => d.targetPowered).length
    readonly property bool anyOn: onCount > 0
    // On: every light in it on (or held by a build 32 hub).
    readonly property bool held: (App.hub.holds || []).some(h => h.kind === "group" && h.sourceId === card.group.id)
    readonly property bool on: held || (online.length > 0 && onCount === online.length)
    readonly property var colors: online.filter(d => d.powered).map(d => d.color).slice(0, 3)
    readonly property bool reachable: online.length > 0
    signal adjust()
    signal edit()

    implicitWidth: 220
    implicitHeight: 92
    opacity: reachable ? 1 : 0.55

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusMd
        color: Theme.surface
        border.color: area.containsMouse ? Theme.lineStrong : Theme.line
        clip: true

        Repeater {
            model: card.colors
            delegate: Glow {
                required property string modelData
                required property int index
                width: 150
                height: 150
                x: 10 + index * 60 - 40
                y: -50
                color: modelData
                strength: 0.4
            }
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: if (card.reachable) card.adjust()
    }

    Column {
        anchors.left: parent.left
        anchors.right: pencil.left
        anchors.bottom: parent.bottom
        anchors.margins: 14
        anchors.rightMargin: 10
        spacing: 2
        Text {
            width: parent.width
            elide: Text.ElideRight
            text: card.group.name
            color: card.anyOn ? Theme.text : Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeBody
            font.weight: Font.DemiBold
        }
        Text {
            width: parent.width
            elide: Text.ElideRight
            text: card.devices.length === 0 ? "No lights"
                  : card.onCount === 0 ? "All " + card.devices.length + " off"
                  : card.onCount + " of " + card.devices.length + " on"
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeMeta
            font.features: { "tnum": 1 }
        }
    }

    // Change the group: its name and lights.
    Rectangle {
        id: pencil
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: power.left
        anchors.rightMargin: 8
        width: 36
        height: 36
        radius: 18
        color: pencilArea.pressed ? Theme.line : Qt.rgba(0, 0, 0, 0.25)
        border.color: Theme.lineStrong
        Icon {
            anchors.centerIn: parent
            size: 16
            path: "M4 20h4L19 9l-4-4L4 16zM14 6l4 4"
            color: Theme.text
        }
        MouseArea {
            id: pencilArea
            anchors.fill: parent
            anchors.margins: -6
            cursorShape: Qt.PointingHandCursor
            onClicked: card.edit()
        }
        Accessible.role: Accessible.Button
        Accessible.name: "Change " + card.group.name
    }

    PowerButton {
        id: power
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: 12
        on: card.on
        pending: card.online.some(d => d.powerPending)
        name: card.group.name
        enabled: card.reachable
        onPressed: card.on ? App.hub.groupOff(card.group.id) : App.hub.groupOn(card.group.id)
    }
}
