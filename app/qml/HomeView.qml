import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore
import LumenApp

// Lights: the lights' totals, then Rooms: every room as a card, glowing when its lights are on, with an On/Off button;
// tapping one adjusts the room, its arrow shows its lights under its row.
Flickable {
    id: view

    property bool narrow: false
    property string selectedSerial
    signal openDevice(var device)
    signal openGroup(string title, var lights)

    contentWidth: width
    contentHeight: column.implicitHeight + topMargin + bottomMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    // Expand the room and bring its row into view.
    function scrollToRoom(room) {
        if (!isExpanded(room))
            toggleExpanded(room)
        for (let i = 0; i < rows.count; ++i) {
            const item = rows.itemAt(i)
            if (item && item.rooms.includes(room)) {
                contentY = Math.min(item.y + roomGrid.y + column.y - 16, contentHeight - height - topMargin)
                return
            }
        }
    }
    Behavior on contentY { enabled: !view.moving && view.dragLook === null; NumberAnimation { duration: 350; easing.type: Easing.OutCubic } }

    ColumnLayout {
        id: column
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 1240)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 28

        // Page head: greeting on the left, totals on the right; stacks when narrow.
        GridLayout {
            Layout.fillWidth: true
            columns: view.narrow ? 1 : 2
            rowSpacing: 16

            Column {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBottom
                spacing: 4
                Text {
                    text: (App.manager.viaHub ? "EVERY ROOM · THROUGH LUMEN HUB"
                           : App.hub.loading ? "EVERY ROOM · LOADING" : "EVERY ROOM · NOT CONNECTED TO LUMEN HUB")
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.letterSpacing: 1.4
                }
                Text {
                    text: "Lights"
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: view.narrow ? 32 : Theme.sizeH1
                    font.weight: Font.DemiBold
                    font.letterSpacing: -0.8
                }
            }

            Row {
                Layout.alignment: Qt.AlignBottom | (view.narrow ? Qt.AlignLeft : Qt.AlignRight)
                spacing: 28
                Stat { value: App.rooms.onCount; label: "of " + App.rooms.deviceCount + " lights on" }
                Stat { value: App.rooms.litRoomCount; label: App.rooms.litRoomCount === 1 ? "room lit" : "rooms lit" }
                Stat {
                    value: App.rooms.notRespondingCount
                    label: "not responding"
                    valueColor: App.rooms.notRespondingCount ? Theme.crit : Theme.ok
                }
                Stat {
                    visible: App.rooms.rememberedCount > 0
                    value: App.rooms.rememberedCount
                    label: "without power"
                    valueColor: Theme.muted
                }
            }
        }

        LoadingBanner {
            Layout.fillWidth: true
        }

        HubQuietBanner {
            Layout.fillWidth: true
        }

        SetupNetworks {
            compact: true
            Layout.fillWidth: true
        }

        // Every light at once.
        LumenButton {
            Layout.topMargin: -12
            text: "Adjust all lights"
            enabled: App.rooms.deviceCount > App.rooms.offlineCount
            onClicked: view.openGroup("All lights", App.manager.allDevices())
        }

        // Groups: lights from any rooms the household names ("Downstairs"), kept by Lumen Hub.
        ColumnLayout {
            Layout.fillWidth: true
            visible: App.hub.connected
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text {
                    text: "GROUPS"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.weight: Font.Medium
                    font.letterSpacing: 1.4
                }
                Item { Layout.fillWidth: true }
                LumenButton {
                    kind: "ghost"
                    text: "+ New group"
                    onClicked: groupEditor.openNew()
                }
            }
            Flow {
                Layout.fillWidth: true
                visible: (App.hub.groups || []).length > 0
                spacing: roomGrid.gap
                Repeater {
                    model: App.hub.groups
                    delegate: GroupCard {
                        required property var modelData
                        group: modelData
                        width: roomGrid.cellWidth
                        height: 92
                        onAdjust: view.openGroup(modelData.name, devices)
                        onEdit: groupEditor.openGroup(modelData)
                    }
                }
            }
        }

        // Rooms: every room, in the same place whether it's on or off. Expanding one opens its lights in a
        // band under that row.
        ColumnLayout {
            id: roomGrid
            Layout.fillWidth: true
            spacing: 12

            readonly property int gap: 12
            readonly property int columns: view.narrow ? 2 : Math.max(1, Math.floor((width + gap) / (220 + gap)))
            readonly property real cellWidth: (width - (columns - 1) * gap) / columns

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text {
                    text: "ROOMS"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.weight: Font.Medium
                    font.letterSpacing: 1.4
                }
                Item { Layout.fillWidth: true }
                LumenButton {
                    kind: "ghost"
                    visible: view.roomList.length > 0
                    readonly property bool anyOpen: view.roomList.some(r => view.isExpanded(r))
                    text: anyOpen ? "Collapse all" : "Expand all"
                    onClicked: view.setExpanded(anyOpen ? [] : view.roomList.map(r => r.groupId))
                }
                LumenButton {
                    kind: "ghost"
                    text: "Everything off"
                    visible: App.rooms.onCount > 0
                    onClicked: App.manager.setAllPower(false)
                }
            }

            Text {
                visible: view.roomList.length === 0
                text: "Looking for lights on your network…"
                color: Theme.faint
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
            }

            Repeater {
                id: rows
                model: Math.ceil(view.roomList.length / roomGrid.columns)
                delegate: ColumnLayout {
                    id: roomRow
                    required property int index
                    readonly property var rooms: view.roomList.slice(index * roomGrid.columns, (index + 1) * roomGrid.columns)
                    Layout.fillWidth: true
                    spacing: 12

                    // The Item takes its width from the layout. Left to the layout, the Row's own
                    // width (its tiles) would hold the grid at its widest, and the column count
                    // follows the grid's width: once wide, it would never wrap again.
                    Item {
                        Layout.fillWidth: true
                        implicitHeight: 92

                        Row {
                            spacing: roomGrid.gap
                            Repeater {
                                model: roomRow.rooms
                                delegate: RoomCard {
                                    required property var modelData
                                    room: modelData
                                    expanded: view.isExpanded(modelData)
                                    width: roomGrid.cellWidth
                                    height: 92
                                    onToggled: view.toggleExpanded(modelData)
                                    onAdjust: view.openGroup(modelData.name, modelData.devices)
                                    dragHost: view
                                }
                            }
                        }
                    }

                    Repeater {
                        model: roomRow.rooms.filter(r => view.isExpanded(r))
                        delegate: RoomBand {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.topMargin: 4
                            room: modelData
                            notchX: roomRow.rooms.indexOf(modelData) * (roomGrid.cellWidth + roomGrid.gap) + roomGrid.cellWidth / 2
                            narrow: view.narrow
                            selectedSerial: view.selectedSerial
                            onOpenDevice: d => view.openDevice(d)
                            dragHost: view
                        }
                    }
                }
            }
        }
    }

    // Drag and drop: drag a light or room onto another to copy its look there (on a touch screen,
    // hold it first). The tiles' LookDrag calls these; `dragLook` is { name, serials, color, lit } while a drag is on.
    property var dragLook: null
    property point dragPoint   // in the window
    function beginDrag(look, point) {
        dragPoint = point
        dragLook = look
    }
    function moveDrag(point) { dragPoint = point }
    function endDrag(drop) {
        if (dragLook && drop)
            dragChip.Drag.drop()   // the DropTarget under the pointer, if any, calls dropOn()
        else if (dragLook)
            dragChip.Drag.cancel()
        dragLook = null
    }
    function canDrop(serials) { return dragLook !== null && serials.some(s => !dragLook.serials.includes(s)) }
    function dropOn(serials, name) {
        if (dragLook)
            App.copier.start(dragLook.serials, serials, dragLook.name, name)
    }

    // What's being dragged: a chip with the look's colour and name, under the pointer.
    Rectangle {
        id: dragChip
        // contentY is named so the chip stays under the finger while the page scrolls under it.
        readonly property point at: view.dragLook !== null && view.contentY !== undefined
            ? view.contentItem.mapFromItem(null, view.dragPoint) : Qt.point(0, 0)
        visible: view.dragLook !== null
        z: 10
        x: at.x - 18
        y: at.y - height / 2
        width: chipRow.implicitWidth + 28
        height: 40
        radius: 20
        color: Theme.raised
        border.color: Theme.lineStrong
        Drag.active: view.dragLook !== null
        Drag.keys: ["lumen/look"]
        Drag.hotSpot.x: 18
        Drag.hotSpot.y: height / 2

        Row {
            id: chipRow
            anchors.verticalCenter: parent.verticalCenter
            x: 10
            spacing: 8
            Orb {
                anchors.verticalCenter: parent.verticalCenter
                width: 20
                height: 20
                color: view.dragLook ? view.dragLook.color : Theme.unlit
                lit: view.dragLook !== null && view.dragLook.lit
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: view.dragLook ? "Copy " + view.dragLook.name : ""
                color: Theme.text
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
                font.weight: Font.DemiBold
            }
        }
    }

    // While dragging near the top or bottom edge, scroll so any tile can be reached.
    Timer {
        interval: 16
        repeat: true
        running: view.dragLook !== null
        onTriggered: {
            const y = dragChip.at.y - view.contentY
            const edge = 70
            const step = y < edge ? -(edge - y) / 4 : y > view.height - edge ? (y - view.height + edge) / 4 : 0
            if (step)
                view.contentY = Math.max(-view.topMargin, Math.min(view.contentHeight - view.height + view.bottomMargin,
                                                                   view.contentY + step))
        }
    }

    GroupEditor { id: groupEditor }

    // A copy in progress, then how it went; pinned to the bottom of Home.
    CopyBar {
        parent: view
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: view.narrow ? 96 : 24
        width: Math.min(view.width - 32, 560)
    }

    // Rooms in display order, refreshed when rooms come, go or are re-sorted.
    property var roomList: App.rooms.all()
    Connections {
        target: App.rooms
        function onRowsInserted() { view.roomList = App.rooms.all() }
        function onRowsRemoved() { view.roomList = App.rooms.all() }
        function onRowsMoved() { view.roomList = App.rooms.all() }
        function onModelReset() { view.roomList = App.rooms.all() }
    }

    // Which rooms are expanded, by group id; remembered between launches.
    Settings {
        id: homeSettings
        category: "home"
        property string expandedRooms
    }
    // The page keeps its own list and saves it: Settings reads its file after the page is built without saying so,
    // and a list bound to it showed rooms closed that it held open, so the first tap seemed to do nothing.
    property var expandedIds: []
    Component.onCompleted: expandedIds = homeSettings.expandedRooms ? homeSettings.expandedRooms.split(",") : []
    function isExpanded(room) { return expandedIds.includes(room.groupId) }
    function setExpanded(ids) {
        expandedIds = ids
        homeSettings.expandedRooms = ids.join(",")
    }
    function toggleExpanded(room) {
        setExpanded(isExpanded(room) ? expandedIds.filter(id => id !== room.groupId) : expandedIds.concat([room.groupId]))
    }

    component Stat: Column {
        property int value
        property string label
        property color valueColor: Theme.text
        spacing: 2
        Text {
            text: parent.value
            color: parent.valueColor
            font.family: Theme.fontDisplay
            font.pixelSize: 24
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
        }
        Text {
            text: parent.label
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeMeta
        }
    }
}
