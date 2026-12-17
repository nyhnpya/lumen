import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Every device with its LAN identity, filterable, one selected. Older firmware than another light of
// the same product shows amber; a device that isn't answering shows "no reply" instead of its IP.
Panel {
    id: table

    property var selected: null
    signal picked(var device)

    readonly property var columns: [
        { title: "Label", width: 0 },        // takes the rest
        { title: "Signal", width: 112 },     // next to the label, so it shows when the table scrolls sideways
        { title: "Room", width: 100 },
        { title: "Product", width: 130 },
        { title: "FW", width: 54 },
        { title: "Network", width: 150 },
        { title: "Cloud", width: 80 },
    ]
    readonly property int fixedWidth: 626            // all but Label
    readonly property int minimumWidth: fixedWidth + 150

    Column {
        width: parent.width
        spacing: 12

        RowLayout {
            width: parent.width
            Text {
                text: "DEVICES"
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeEyebrow
                font.weight: Font.Medium
                font.letterSpacing: 1.4
                Layout.fillWidth: true
            }
            LumenField {
                id: filter
                Layout.preferredWidth: 220
                placeholderText: "Filter by label, room, network, IP, MAC"
                Accessible.name: "Filter devices"
            }
        }

        // Wide enough for every column; scrolls sideways inside the panel when it isn't.
        Flickable {
            width: parent.width
            height: rows.height
            contentWidth: Math.max(width, table.minimumWidth)
            contentHeight: rows.height
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.horizontal: ScrollBar { policy: contentWidth > width ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }

            Column {
                id: rows
                width: parent.width > 0 ? Math.max(parent.width, table.minimumWidth) : 0

                Row {
                    height: 32
                    Repeater {
                        model: table.columns
                        delegate: Text {
                            required property var modelData
                            width: modelData.width || rows.width - table.fixedWidth
                            leftPadding: 10
                            height: 32
                            verticalAlignment: Text.AlignVCenter
                            text: modelData.title.toUpperCase()
                            color: Theme.faint
                            font.family: Theme.fontBody
                            font.pixelSize: 11
                            font.weight: Font.Medium
                            font.letterSpacing: 1.1
                        }
                    }
                }
                Rectangle { width: rows.width; height: 1; color: Theme.line }

                Repeater {
                    model: App.devices
                    delegate: Rectangle {
                        id: row
                        required property var device
                        readonly property bool matches: {
                            const q = filter.text.trim().toLowerCase()
                            return !q || [device.label, device.group, device.address, device.serial, device.productName, App.network(device)]
                                .join(" ").toLowerCase().includes(q)
                        }
                        readonly property bool lit: device.online && device.powered
                        visible: matches
                        width: rows.width
                        height: matches ? 48 : 0
                        color: table.selected === device ? Theme.alpha(Theme.accent, 0.08)
                             : hover.containsMouse ? Qt.rgba(1, 1, 1, 0.03) : "transparent"

                        MouseArea {
                            id: hover
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: table.picked(row.device)
                        }

                        Row {
                            anchors.verticalCenter: parent.verticalCenter
                            // Label, with the IP (or "no reply") underneath.
                            Item {
                                width: rows.width - table.fixedWidth
                                height: 48
                                Rectangle {
                                    id: dot
                                    x: 10
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 10; height: 10; radius: 5
                                    color: row.lit ? row.device.color : Theme.unlit
                                }
                                Column {
                                    anchors.left: dot.right
                                    anchors.leftMargin: 8
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    Text {
                                        width: parent.width
                                        elide: Text.ElideRight
                                        text: row.device.label || row.device.serial
                                        color: Theme.text
                                        font.family: Theme.fontBody
                                        font.pixelSize: Theme.sizeSmall
                                    }
                                    Text {
                                        width: parent.width
                                        elide: Text.ElideRight
                                        text: row.device.online ? row.device.address : "no reply"
                                        color: row.device.online ? Theme.faint : Theme.crit
                                        font.family: Theme.fontMono
                                        font.pixelSize: 11
                                    }
                                }
                            }
                            Item {
                                width: 112
                                height: 48
                                SignalBars {
                                    x: 10
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: row.device.online
                                    rssi: row.device.rssi
                                }
                            }
                            Cell { width: 100; text: row.device.group || "—" }
                            Cell { width: 130; text: row.device.productName || "—" }
                            Cell {
                                width: 54
                                mono: true
                                text: row.device.firmware || "—"
                                color: row.device.firmwareBehind ? Theme.warn : Theme.muted
                                ToolTip.visible: row.device.firmwareBehind && fwHover.containsMouse
                                ToolTip.text: "Another " + row.device.productName + " here runs " + row.device.newestFirmware
                                MouseArea { id: fwHover; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                            }
                            Cell {
                                width: 150
                                text: App.network(row.device) || "—"
                                color: Theme.muted
                            }
                            // Whether the LIFX account knows this light (Alexa and the LIFX app go through it).
                            Cell {
                                readonly property string state: (App.cloud.revision, App.cloud.status(row.device.serial))
                                width: 80
                                text: ({ linked: "Linked", offline: "Offline", missing: "Missing" })[state] || "—"
                                color: state === "linked" ? Theme.ok : state === "offline" ? Theme.warn
                                     : state === "missing" ? Theme.crit : Theme.faint
                            }
                        }
                        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
                    }
                }
            }
        }
    }

    component Cell: Text {
        property bool mono: false
        height: 48
        leftPadding: 10
        rightPadding: 6
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        color: Theme.text
        font.family: mono ? Theme.fontMono : Theme.fontBody
        font.pixelSize: mono ? Theme.sizeMeta : Theme.sizeSmall
        font.features: { "tnum": 1 }
    }
}
