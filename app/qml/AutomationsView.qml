import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Automations: schedules that Lumen Hub keeps and runs itself, with this Mac asleep or away. Where
// the home is (for sunrise and sunset) at the top, then each schedule in plain words with when it
// runs next. Editing happens in ScheduleEditor.
Flickable {
    id: view

    property bool narrow: false
    readonly property bool connected: App.hub.status === "connected"
    readonly property var place: App.hub.place
    readonly property var schedules: App.hub.schedules

    contentWidth: width
    contentHeight: column.implicitHeight + 2 * topMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    // Re-evaluated each minute, so "in 12 min" and "today" stay true.
    property date now: new Date()
    Timer { interval: 30000; running: true; repeat: true; onTriggered: view.now = new Date() }

    // ---- Words -------------------------------------------------------------------------------

    function clock(ms) {
        return Qt.formatTime(new Date(ms), Qt.locale().timeFormat(Locale.ShortFormat))
    }
    function minutesText(m) {
        const h = Math.floor(m / 60), r = m % 60
        return h > 0 ? (r > 0 ? h + " h " + r + " min" : h + " h") : r + " min"
    }
    function whenText(kind, minutes) {
        if (kind === "time")
            return "at " + clock(new Date(2000, 0, 1, Math.floor(minutes / 60), minutes % 60).getTime())
        const event = { sunrise: "sunrise", sunset: "sunset", dawn: "dawn", dusk: "dusk" }[kind]
        if (minutes === 0)
            return "at " + event
        return minutesText(Math.abs(minutes)) + (minutes < 0 ? " before " : " after ") + event
    }
    function daysText(days) {
        if (days === 0x7F) return "every day"
        if (days === 0x3E) return "on weekdays"
        if (days === 0x41) return "at weekends"
        if (days === 0) return "on no days"
        const names = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"]
        return "on " + names.filter((n, i) => days & (1 << i)).join(", ")
    }
    // Rooms by their hub id ("lifx-" and the group id), lights by theirs ("lifx-" and the serial).
    function targetName(id) {
        const hex = id.startsWith("lifx-") ? id.slice(5) : id
        const room = App.rooms.all().find(r => r.groupId === hex)
        if (room)
            return room.name
        const light = App.manager.allDevices().find(d => d.serial.replace(/:/g, "") === hex)
        return light ? light.label : "a light that's gone"
    }
    function targetsText(targets) {
        if (targets.length === 0)
            return "Every light"
        const names = targets.map(targetName)
        return names.length <= 2 ? names.join(" and ") : names.slice(0, 2).join(", ") + " and " + (names.length - 2) + " more"
    }
    function actionText(s) {
        if (!s.turnOn)
            return "off"
        const look = []
        if (s.brightness !== undefined && s.brightness !== null)
            look.push(Math.round(s.brightness * 100) + "%")
        if (s.hue !== undefined && s.hue !== null && s.saturation > 0.05)
            look.push("colour")
        else if (s.kelvin !== undefined && s.kelvin !== null)
            look.push(s.kelvin + " K")
        return look.length ? "on at " + look.join(", ") : "on"
    }
    function offText(s) {
        if (!s.turnOn)
            return ""
        const parts = []
        if (s.offAfterMinutes > 0)
            parts.push("after " + minutesText(s.offAfterMinutes))
        if (s.offAtKind)
            parts.push(whenText(s.offAtKind, s.offAtMinutes))
        return parts.length ? "; off " + parts.join(" or ") + (parts.length > 1 ? ", whichever is first" : "") : ""
    }
    function describe(s) {
        if (!s || !s.targets)
            return ""
        return targetsText(s.targets) + " " + actionText(s) + ", " + whenText(s.atKind, s.atMinutes) + ", "
               + daysText(s.days) + offText(s)
    }
    function dayWord(ms) {
        const d = new Date(ms), today = new Date(view.now)
        const days = Math.round((new Date(d.getFullYear(), d.getMonth(), d.getDate())
                                 - new Date(today.getFullYear(), today.getMonth(), today.getDate())) / 86400000)
        return days === 0 ? "today" : days === 1 ? "tomorrow" : Qt.formatDate(d, "dddd")
    }
    function nextText(s) {
        if (!s.enabled)
            return "Off"
        if (s.nextOff > 0 && s.nextOff > view.now.getTime())
            return "On now, until " + dayWord(s.nextOff) + " " + clock(s.nextOff)
        if (s.nextOn > 0)
            return "Next: " + dayWord(s.nextOn) + " " + clock(s.nextOn)
        if (s.atKind !== "time" && !view.place.known)
            return "Waiting for where home is"
        return "Won't run"
    }

    ColumnLayout {
        id: column
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 980)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 22

        // Head.
        RowLayout {
            Layout.fillWidth: true
            Column {
                Layout.fillWidth: true
                spacing: 4
                Text {
                    text: "RUN BY LUMEN HUB, WITH THIS MAC ASLEEP OR AWAY"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.letterSpacing: 1.4
                }
                Text {
                    text: "Automations"
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: view.narrow ? 32 : Theme.sizeH1
                    font.weight: Font.DemiBold
                    font.letterSpacing: -0.8
                }
            }
            LumenButton {
                Layout.alignment: Qt.AlignBottom
                text: "New schedule"
                enabled: view.connected
                onClicked: editor.openNew()
            }
        }

        // Without the hub there's nothing to show or change.
        Panel {
            Layout.fillWidth: true
            visible: !view.connected
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: App.hub.enabled
                      ? "Automations live on Lumen Hub. Lumen will show them here as soon as it can reach the hub."
                      : "Automations live on Lumen Hub. Turn on Settings › Lumen Hub to see and change them."
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeBody
            }
        }

        // Where home is.
        Panel {
            Layout.fillWidth: true
            visible: view.connected
            ColumnLayout {
                width: parent.width
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 14
                    Icon {
                        size: 22
                        path: "M12 21s-7-6.2-7-11.5a7 7 0 0 1 14 0C19 14.8 12 21 12 21zM12 12a2.5 2.5 0 1 0 0-5a2.5 2.5 0 0 0 0 5"
                        color: view.place.known ? Theme.accent : Theme.muted
                    }
                    Column {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            text: view.place.known ? (view.place.label || "Home") : "Where's home?"
                            color: Theme.text
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeBody
                            font.weight: Font.Medium
                        }
                        Text {
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: !view.place.known
                                  ? "Sunrise and sunset schedules need to know where your home is. It goes to your hub and nowhere else."
                                  : [view.place.sunrise > 0 ? "Sunrise " + view.clock(view.place.sunrise) : "",
                                     view.place.sunset > 0 ? "sunset " + view.clock(view.place.sunset) : "",
                                     "today · " + view.place.timeZone].filter(t => t).join(" · ")
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                            font.features: { "tnum": 1 }
                        }
                    }
                    LumenButton {
                        visible: view.place.known && !placeForm.visible
                        kind: "ghost"
                        text: "Change"
                        onClicked: placeForm.open = true
                    }
                }

                // Setting it: this Mac's location, or a city or ZIP.
                ColumnLayout {
                    id: placeForm
                    property bool open: false
                    Layout.fillWidth: true
                    visible: !view.place.known || open
                    spacing: 8

                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        LumenButton {
                            text: App.location.busy ? "Finding…" : "Use this Mac's location"
                            enabled: App.location.supported && !App.location.busy
                            onClicked: App.location.locate()
                        }
                        LumenField {
                            id: placeText
                            width: 220
                            placeholderText: "City or ZIP code"
                            onAccepted: App.location.lookUp(text)
                        }
                        LumenButton {
                            kind: "ghost"
                            text: "Look up"
                            enabled: placeText.text.trim().length > 0 && !App.location.busy
                            onClicked: App.location.lookUp(placeText.text)
                        }
                        LumenButton {
                            visible: view.place.known
                            kind: "ghost"
                            text: "Cancel"
                            onClicked: placeForm.open = false
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: App.location.error.length > 0
                        wrapMode: Text.Wrap
                        text: App.location.error
                        color: Theme.crit
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                }
            }
        }

        Connections {
            target: App.location
            function onFound(latitude, longitude, timeZone, label) {
                App.hub.setPlace(latitude, longitude, timeZone, label)
                placeForm.open = false
                placeText.text = ""
            }
        }

        // The schedules.
        Text {
            visible: view.connected
            text: "SCHEDULES"
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeEyebrow
            font.weight: Font.Medium
            font.letterSpacing: 1.4
        }

        Panel {
            Layout.fillWidth: true
            visible: view.connected && view.schedules.length === 0
            Column {
                width: parent.width
                spacing: 12
                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: "No schedules yet. Turn lights on at a time or with the sun, on the days you choose, and "
                          + "off again later. A few to start from:"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeBody
                }
                Flow {
                    width: parent.width
                    spacing: 8
                    Chip {
                        text: "Porch on at sunset, off at 11 pm"
                        onClicked: editor.openNew({ name: "Porch light", atKind: "sunset", atMinutes: 0,
                                                    offAtKind: "time", offAtMinutes: 23 * 60 })
                    }
                    Chip {
                        text: "Wake up at 6:30 on weekdays"
                        onClicked: editor.openNew({ name: "Wake up", atKind: "time", atMinutes: 6 * 60 + 30, days: 0x3E,
                                                    brightness: 0.8, kelvin: 4000, fadeMs: 600000, offAfterMinutes: 90 })
                    }
                    Chip {
                        text: "Everything off at midnight"
                        onClicked: editor.openNew({ name: "Lights out", atKind: "time", atMinutes: 0, turnOn: false })
                    }
                }
            }
        }

        Repeater {
            model: view.connected ? view.schedules : []
            delegate: Rectangle {
                id: row
                required property var modelData
                property bool confirming: false
                Layout.fillWidth: true
                implicitHeight: rowLayout.implicitHeight + 32
                radius: Theme.radiusMd
                color: rowArea.containsMouse ? Theme.raised : Theme.surface
                border.color: Theme.line
                opacity: modelData.enabled ? 1 : 0.6

                MouseArea {
                    id: rowArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: editor.openExisting(row.modelData)
                }

                RowLayout {
                    id: rowLayout
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 18
                    anchors.rightMargin: 16
                    spacing: 16

                    Icon {
                        size: 20
                        path: row.modelData.atKind === "time" ? "M12 7v5l3 2M21 12a9 9 0 1 1-18 0a9 9 0 0 1 18 0"
                              : "M12 3v2M12 19v2M5 12H3M21 12h-2M6.3 6.3L4.9 4.9M19.1 19.1l-1.4-1.4M6.3 17.7l-1.4 1.4M19.1 4.9l-1.4 1.4M16 12a4 4 0 1 1-8 0a4 4 0 0 1 8 0"
                        color: row.modelData.enabled ? Theme.accent : Theme.muted
                    }
                    Column {
                        Layout.fillWidth: true
                        spacing: 3
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: row.modelData.name || "Schedule"
                            color: Theme.text
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeBody
                            font.weight: Font.DemiBold
                        }
                        Text {
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: view.describe(row.modelData)
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                        }
                        Text {
                            text: view.nextText(row.modelData)
                            color: row.modelData.nextOff > view.now.getTime() ? Theme.accent : Theme.faint
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeMeta
                            font.features: { "tnum": 1 }
                        }
                    }
                    // Delete, asked in place: the trash first, then Delete or Keep.
                    AbstractButton {
                        id: trash
                        visible: !row.confirming
                        implicitWidth: 32
                        implicitHeight: 32
                        hoverEnabled: true
                        onClicked: row.confirming = true
                        Accessible.name: "Delete " + (row.modelData.name || "schedule")
                        ToolTip.visible: hovered
                        ToolTip.text: "Delete"
                        ToolTip.delay: 600
                        background: Rectangle {
                            radius: width / 2
                            color: trash.hovered ? Theme.line : "transparent"
                        }
                        contentItem: Item {
                            Icon {
                                anchors.centerIn: parent
                                size: 17
                                path: "M4 7h16M10 11v6M14 11v6M5 7l1 13h12l1-13M9 7V4h6v3"
                                color: trash.hovered ? Theme.crit : Theme.muted
                            }
                        }
                    }
                    Text {
                        visible: row.confirming
                        text: "Delete?"
                        color: Theme.text
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                    LumenButton {
                        visible: row.confirming
                        kind: "danger"
                        text: "Delete"
                        onClicked: { row.confirming = false; App.hub.removeSchedule(row.modelData.id) }
                    }
                    LumenButton {
                        visible: row.confirming
                        kind: "ghost"
                        text: "Keep"
                        onClicked: row.confirming = false
                    }
                    GlowSwitch {
                        visible: !row.confirming
                        checked: row.modelData.enabled
                        onClicked: {
                            const s = Object.assign({}, row.modelData)
                            s.enabled = !s.enabled
                            App.hub.saveSchedule(s)
                        }
                        Accessible.name: (row.modelData.enabled ? "Turn off " : "Turn on ") + (row.modelData.name || "schedule")
                    }
                }
            }
        }
    }

    ScheduleEditor {
        id: editor
        narrow: view.narrow
        describe: s => view.describe(s)
    }

    // Development: --schedule-editor opens the editor with a sample, for screenshots.
    Component.onCompleted: {
        if (Qt.application.arguments.includes("--schedule-editor"))
            Qt.callLater(() => editor.openNew({ name: "Porch light", atKind: "sunset", atMinutes: -20, brightness: 0.6,
                                                kelvin: 2700, offAtKind: "time", offAtMinutes: 23 * 60, offAfterMinutes: 240 }))
    }
}
