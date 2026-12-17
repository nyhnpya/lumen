import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// The menu bar panel: every room with its colours, an on/off switch and brightness; a room
// expands to its lights. Drops down under the menu bar icon and hides when you click elsewhere.
Window {
    id: panel

    signal openLumen()
    // When it last hid: a click on the menu bar icon that hid it shouldn't show it again at once.
    property real hiddenAt: 0
    property var expanded: ({})   // groupId -> true

    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.NoDropShadowWindowHint
    color: "transparent"
    width: 340
    height: Math.min(card.implicitHeight, 560)
    onActiveChanged: if (!active && visible) hide()
    onVisibleChanged: if (!visible) hiddenAt = Date.now()

    // Under `icon` (the menu bar icon's screen rectangle), kept on screen.
    function showUnder(icon) {
        const screenRight = Screen.virtualX + Screen.desktopAvailableWidth
        x = Math.max(Screen.virtualX + 8, Math.min(icon.x + icon.width / 2 - width / 2, screenRight - width - 8))
        y = icon.y + icon.height + 6
        show()
        raise()
        App.dock.activate()
        requestActivate()
    }
    function toggleUnder(icon) {
        if (visible)
            hide()
        else if (Date.now() - hiddenAt > 300)
            showUnder(icon)
    }

    Rectangle {
        id: card
        anchors.fill: parent
        implicitHeight: content.implicitHeight + 24
        radius: Theme.radiusMd
        color: Theme.raised
        border.color: Theme.lineStrong
        clip: true

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            // Head: totals.
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 4
                Layout.rightMargin: 4
                Text {
                    text: "Lumen Home"
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: App.rooms.deviceCount === 0 ? "Looking for lights…"
                        : App.rooms.onCount + " of " + App.rooms.deviceCount + " on"
                          + (App.rooms.notRespondingCount ? " · " + App.rooms.notRespondingCount + " not responding" : "")
                    color: App.rooms.notRespondingCount ? Theme.crit : Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeMeta
                    font.features: { "tnum": 1 }
                }
            }

            // Rooms.
            Flickable {
                Layout.fillWidth: true
                Layout.preferredHeight: roomColumn.implicitHeight
                Layout.maximumHeight: 560 - 24 - 90
                contentHeight: roomColumn.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}

                Column {
                    id: roomColumn
                    width: parent.width
                    spacing: 4

                    Repeater {
                        model: App.rooms
                        delegate: RoomRow {}
                    }
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.line }

            RowLayout {
                Layout.fillWidth: true
                LumenButton {
                    text: "Open Lumen Home"
                    onClicked: { panel.hide(); panel.openLumen() }
                }
                Item { Layout.fillWidth: true }
                LumenButton {
                    kind: "ghost"
                    text: "Quit"
                    onClicked: Qt.quit()
                }
            }
        }
    }

    // A room: its colours, name and state, a switch, and brightness; expands to its lights.
    component RoomRow: Column {
        id: row
        required property var room
        readonly property bool open: panel.expanded[room.groupId] === true
        readonly property bool reachable: room.count > room.offlineCount
        width: roomColumn.width
        spacing: 2

        Rectangle {
            width: parent.width
            height: 68
            radius: Theme.radiusSm
            color: rowHover.containsMouse ? Qt.rgba(1, 1, 1, 0.04) : "transparent"
            opacity: row.reachable ? 1 : 0.55

            MouseArea {
                id: rowHover
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    const e = Object.assign({}, panel.expanded)
                    if (e[row.room.groupId]) delete e[row.room.groupId]; else e[row.room.groupId] = true
                    panel.expanded = e
                }
                Accessible.name: (row.open ? "Hide the lights in " : "Show the lights in ") + row.room.name
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                anchors.topMargin: 8
                anchors.bottomMargin: 6
                spacing: 4

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Swatches { colors: row.room.litColors }
                    Column {
                        Layout.fillWidth: true
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: row.room.name
                            color: row.room.onCount ? Theme.text : Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                            font.weight: Font.DemiBold
                        }
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: App.describeRoom(row.room)
                            color: row.room.notRespondingCount ? Theme.crit : Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: 11
                            font.features: { "tnum": 1 }
                        }
                    }
                    Icon {
                        size: 14
                        path: "M6 9l6 6 6-6"
                        color: Theme.muted
                        rotation: row.open ? 180 : 0
                    }
                    GlowSwitch {
                        checked: row.room.anyTargetOn
                        pending: row.room.pendingCount > 0
                        enabled: row.reachable
                        onClicked: App.manager.setGroupPower(row.room.groupId, !row.room.anyTargetOn)
                        Accessible.name: "Power every light in " + row.room.name
                    }
                }
                LumenSlider {
                    Layout.fillWidth: true
                    from: 0.01
                    to: 1
                    target: row.room.brightness
                    enabled: row.reachable && row.room.onCount > 0
                    onPreview: v => App.manager.setGroupBrightness(row.room.groupId, v, true)
                    onCommit: v => App.manager.setGroupBrightness(row.room.groupId, v, false)
                    Accessible.name: row.room.name + " brightness"
                }
            }
        }

        // Its lights, indented.
        Repeater {
            model: row.open ? row.room.devices : []
            delegate: LightRow {}
        }
    }

    component LightRow: Item {
        id: light
        required property var modelData
        readonly property var d: modelData
        readonly property bool lit: d.online && d.powered
        width: roomColumn.width
        height: 58
        opacity: d.online ? 1 : 0.55

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: 26
            anchors.rightMargin: 8
            anchors.topMargin: 4
            anchors.bottomMargin: 4
            spacing: 2

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Orb {
                    implicitWidth: 14
                    implicitHeight: 14
                    color: light.d.color
                    lit: light.lit
                    brightness: light.d.brightness * 0.5
                }
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: (light.d.label || light.d.serial) + "  ·  " + App.describe(light.d)
                    color: light.d.remembered ? Theme.muted : light.d.lastFailure || !light.d.online ? Theme.crit : light.lit ? Theme.text : Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: 12
                    font.features: { "tnum": 1 }
                }
                GlowSwitch {
                    checked: light.d.targetPowered
                    pending: light.d.powerPending
                    enabled: light.d.online
                    onClicked: App.manager.setPower(light.d.serial, !light.d.targetPowered)
                    Accessible.name: "Power " + (light.d.label || light.d.serial)
                }
            }
            LumenSlider {
                Layout.fillWidth: true
                from: 0.01
                to: 1
                target: light.d.targetBrightness
                enabled: light.d.online && light.d.targetPowered
                onPreview: v => App.manager.setBrightness(light.d.serial, v, true)
                onCommit: v => App.manager.setBrightness(light.d.serial, v, false)
                Accessible.name: (light.d.label || light.d.serial) + " brightness"
            }
        }
    }

    // Up to three of a room's lit colours as overlapping dots; one dark dot when all are off.
    component Swatches: Item {
        property var colors: []
        implicitWidth: 34
        implicitHeight: 18
        Rectangle {
            visible: parent.colors.length === 0
            width: 14; height: 14; radius: 7
            anchors.verticalCenter: parent.verticalCenter
            color: Theme.unlit
        }
        Repeater {
            model: parent.colors.slice(0, 3)
            delegate: Rectangle {
                required property string modelData
                required property int index
                x: index * 9
                z: -index
                anchors.verticalCenter: parent.verticalCenter
                width: 14; height: 14; radius: 7
                color: modelData
                border.color: Theme.raised
                border.width: 1.5
            }
        }
    }
}
