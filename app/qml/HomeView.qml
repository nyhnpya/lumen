import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Home: a greeting with whole-home totals, "What's on now", then every room.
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

    function scrollToRoom(room) {
        for (let i = 0; i < rooms.count; ++i) {
            const item = rooms.itemAt(i)
            if (item && item.room === room) {
                contentY = Math.min(item.y + column.y - 16, contentHeight - height - topMargin)
                return
            }
        }
    }
    Behavior on contentY { enabled: !view.moving; NumberAnimation { duration: 350; easing.type: Easing.OutCubic } }

    // Re-evaluated once a minute so the greeting follows the time of day.
    property date now: new Date()
    Timer { interval: 60000; running: true; repeat: true; onTriggered: view.now = new Date() }
    readonly property string partOfDay: {
        const h = now.getHours()
        return h < 5 ? "night" : h < 12 ? "morning" : h < 17 ? "afternoon" : h < 22 ? "evening" : "night"
    }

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
                    text: (Qt.formatDate(view.now, "dddd") + " " + view.partOfDay).toUpperCase()
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.letterSpacing: 1.4
                }
                Text {
                    text: view.partOfDay === "night" ? "Good night." : "Good " + view.partOfDay + "."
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
                    value: App.rooms.offlineCount
                    label: "not responding"
                    valueColor: App.rooms.offlineCount ? Theme.crit : Theme.ok
                }
            }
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

        OnNowStrip {
            Layout.fillWidth: true
            onJumpTo: room => view.scrollToRoom(room)
        }

        Repeater {
            id: rooms
            model: App.rooms
            delegate: RoomSection {
                Layout.fillWidth: true
                narrow: view.narrow
                selectedSerial: view.selectedSerial
                onOpenDevice: d => view.openDevice(d)
                onOpenGroup: (title, lights) => view.openGroup(title, lights)
            }
        }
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
