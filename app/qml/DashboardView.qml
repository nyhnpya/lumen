import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Home: the whole house at a glance. One tile per system (Lights, Climate, Media, Energy), each
// opening that system's screen, and the scenes to run with one tap.
Flickable {
    id: view

    property bool narrow: false
    signal openSection(int index)

    contentWidth: width
    contentHeight: column.implicitHeight + topMargin + bottomMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    // The greeting follows the time of day.
    readonly property string partOfDay: {
        const h = Clock.now.getHours()
        return h < 5 ? "night" : h < 12 ? "morning" : h < 17 ? "afternoon" : h < 22 ? "evening" : "night"
    }

    // What each tile says, from what the hub and the lights last reported.
    readonly property var thermostat: App.hub.thermostats.length > 0 ? App.hub.thermostats[0] : null
    readonly property var tv: App.hub.tvs.find(t => t.kind !== "appletv") || null
    readonly property var appleTv: App.hub.tvs.find(t => t.kind === "appletv") || null
    readonly property var receiver: App.hub.receivers.length > 0 ? App.hub.receivers[0] : null
    readonly property var energy: App.hub.energy || ({})
    readonly property var outdoor: (App.hub.weather || []).find(w => w.isHome) || null

    function degrees(t, c) { return (t.scale === "F" ? Math.round(c * 9 / 5 + 32) : Math.round(c * 2) / 2) + "°" }
    function appName(t) {
        const a = (t.apps || []).find(x => x.id === t.app)
        return a ? a.name : ""
    }
    // Lumen Hub isn't there: every tile says so instead of what the hub last reported (DDS or nothing).
    readonly property bool offline: App.hubOffline
    readonly property string offlineText: "Not connected to Lumen Hub"

    function kwh(v) { return v >= 100 ? Math.round(v) : v >= 10 ? v.toFixed(1) : v.toFixed(2) }

    ColumnLayout {
        id: column
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 1240)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 28

        // The date and a greeting, with the time across from them.
        RowLayout {
            Layout.fillWidth: true
            spacing: 16

            Column {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBottom
                spacing: 4
                Text {
                    width: parent.width
                    text: Clock.date.toUpperCase()
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.letterSpacing: 1.4
                    elide: Text.ElideRight
                }
                Text {
                    id: greeting
                    width: parent.width
                    text: view.partOfDay === "night" ? "Good night." : "Good " + view.partOfDay + "."
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: view.narrow ? 32 : Theme.sizeH1
                    font.weight: Font.DemiBold
                    font.letterSpacing: -0.8
                    elide: Text.ElideRight
                }
            }

            Row {
                Layout.alignment: Qt.AlignBottom
                spacing: 6
                Accessible.role: Accessible.StaticText
                Accessible.name: Clock.time + (Clock.meridiem ? " " + Clock.meridiem : "")
                Text {
                    id: clockTime
                    text: Clock.time
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: greeting.font.pixelSize
                    font.weight: Font.Light
                    font.letterSpacing: -0.8
                    font.features: { "tnum": 1 }
                }
                Text {
                    visible: text !== ""
                    anchors.baseline: clockTime.baseline
                    text: Clock.meridiem
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.letterSpacing: 1.4
                }
            }
        }

        // Something to think about today: a new quote each day, the same on every screen.
        Column {
            id: quote
            Layout.fillWidth: true
            Layout.topMargin: -8
            spacing: 6
            readonly property var today: { Clock.date; return Quotes.forDay(new Date()) }
            Rectangle { width: 28; height: 2; radius: 1; color: Theme.accent; opacity: 0.8 }
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: quote.today.text
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: view.narrow ? 19 : 22
                font.italic: true
                lineHeight: 1.2
            }
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: "— " + quote.today.by + (quote.today.from ? ", " + quote.today.from : "")
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
            }
        }

        LoadingBanner {
            Layout.fillWidth: true
        }

        ModelMismatchBanner {
            Layout.fillWidth: true
        }

        HubQuietBanner {
            Layout.fillWidth: true
        }

        MissingComputersBanner {
            Layout.fillWidth: true
            onClicked: view.openSection(11)
        }

        GridLayout {
            Layout.fillWidth: true
            columns: view.narrow ? 2 : 4
            columnSpacing: 12
            rowSpacing: 12

            SystemTile {
                title: "Lights"
                glyph: Theme.icons.lights
                section: 1
                value: App.hub.loading || view.offline ? "—" : App.rooms.onCount + " on"
                detail: view.offline ? view.offlineText
                      : App.hub.loading ? "Loading…"
                      : App.rooms.onCount === 0 ? "All " + App.rooms.deviceCount + " off"
                      : App.rooms.litRoomCount + (App.rooms.litRoomCount === 1 ? " room lit" : " rooms lit")
                warning: App.hub.loading || view.offline ? ""
                       : App.hub.connected && !App.hub.lightsCurrent ? "Hub gone quiet"
                       : App.rooms.notRespondingCount > 0 ? App.rooms.notRespondingCount + " not responding" : ""
                glow: !view.offline && App.rooms.litColors.length > 0 ? App.rooms.litColors[0] : "transparent"
            }
            SystemTile {
                readonly property var t: view.thermostat
                title: "Climate"
                glyph: Theme.icons.climate
                section: 2
                value: !view.offline && t && t.online ? view.degrees(t, t.temperature) : "—"
                detail: view.offline ? view.offlineText
                      : App.hub.loading ? "Loading…"
                      : !t ? "No thermostat yet"
                      : !t.online ? t.name + " is offline"
                      : t.wantTarget !== undefined ? "Setting to " + view.degrees(t, t.wantTarget)
                      : t.wantLow !== undefined ? "Setting to " + view.degrees(t, t.wantLow) + "–" + view.degrees(t, t.wantHigh)
                      : t.heating ? "Heating to " + view.degrees(t, t.mode === "heat-cool" ? t.targetLow : t.target)
                      : t.cooling ? "Cooling to " + view.degrees(t, t.mode === "heat-cool" ? t.targetHigh : t.target)
                      : t.mode === "off" ? "Off"
                      : t.eco ? "Eco"
                      : t.mode === "heat-cool" ? view.degrees(t, t.targetLow) + "–" + view.degrees(t, t.targetHigh)
                      : "Set to " + view.degrees(t, t.target)
                glow: view.offline ? "transparent" : t && t.heating ? "#ff8a4c" : t && t.cooling ? "#6ab8ff" : "transparent"
                note: !view.offline && view.outdoor && view.outdoor.error === "" ? Math.round(view.outdoor.temperature) + "° outside" : ""
            }
            SystemTile {
                readonly property bool tvOn: view.tv !== null && view.tv.power === "on"
                readonly property bool appleOn: view.appleTv !== null && view.appleTv.power === "on"
                readonly property bool receiverOn: view.receiver !== null && view.receiver.power
                title: "Media"
                glyph: Theme.icons.media
                section: 3
                value: App.hub.loading || view.offline ? "—" : tvOn || appleOn || receiverOn ? "On" : "Off"
                detail: view.offline ? view.offlineText
                      : App.hub.loading ? "Loading…"
                      : tvOn ? (view.appName(view.tv) || view.tv.name)
                      : appleOn ? view.appleTv.name
                      : receiverOn ? view.receiver.name + " · " + view.receiver.input
                      : view.tv || view.receiver ? "Everything's off" : "Nothing connected yet"
                glow: !view.offline && (tvOn || appleOn || receiverOn) ? "#e76624" : "transparent"
            }
            SystemTile {
                readonly property bool has: view.energy.watts !== undefined
                title: "Energy"
                glyph: Theme.icons.energy
                section: 4
                value: has && !view.offline ? Math.round(view.energy.watts) + " W" : "—"
                detail: view.offline ? view.offlineText
                      : has ? view.kwh(view.energy.todayKwh) + " kWh today"
                      : App.hub.loading ? "Loading…" : "Waiting for the hub"
                glow: "transparent"
            }
        }

        // Timers: the home's, from Lumen Hub, counting down; New timer sets one.
        ColumnLayout {
            Layout.fillWidth: true
            visible: App.hub.connected
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: "TIMERS"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.weight: Font.Medium
                    font.letterSpacing: 1.4
                }
                LumenButton {
                    kind: "ghost"
                    text: "+ New timer"
                    onClicked: timerPopup.open()
                }
            }
            Flow {
                Layout.fillWidth: true
                visible: (App.hub.timers || []).length > 0
                spacing: 10
                Repeater {
                    model: App.hub.timers
                    delegate: TimerCard {
                        required property var modelData
                        timer: modelData
                        width: view.narrow ? (column.width - 10) / 2 : implicitWidth
                    }
                }
            }
        }

        // Light groups ("Downstairs"): one tap switches each on or off. Making and changing them is on Lights.
        ColumnLayout {
            Layout.fillWidth: true
            visible: !view.offline && (App.hub.groups || []).length > 0
            spacing: 12

            Text {
                text: "GROUPS"
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeEyebrow
                font.weight: Font.Medium
                font.letterSpacing: 1.4
            }
            Flow {
                Layout.fillWidth: true
                spacing: 10
                Repeater {
                    model: App.hub.groups
                    delegate: LumenButton {
                        id: groupButton
                        required property var modelData
                        readonly property var online: {
                            App.rooms.deviceCount
                            return App.manager.allDevices().filter(d => modelData.lights.includes(d.serial) && d.online)
                        }
                        // On: every light in it on. A switch: pressed when on, all off; else all on.
                        readonly property bool on: (App.hub.holds || []).some(h => h.kind === "group" && h.sourceId === modelData.id)
                                                   || (online.length > 0 && online.every(d => d.targetPowered))
                        kind: on ? "primary" : "normal"
                        implicitHeight: 48
                        leftPadding: 18
                        rightPadding: 20
                        text: modelData.name + (on ? " · On" : " · Off")
                        enabled: online.length > 0
                        onClicked: on ? App.hub.groupOff(modelData.id) : App.hub.groupOn(modelData.id)
                        Accessible.name: (on ? "Turn off " : "Turn on ") + modelData.name
                    }
                }
            }
        }

        // Scenes: one tap each. The full list, and making them, is in More › Scenes.
        ColumnLayout {
            Layout.fillWidth: true
            visible: !view.offline && App.scenes.count > 0
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: "SCENES"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.weight: Font.Medium
                    font.letterSpacing: 1.4
                }
                LumenButton {
                    kind: "ghost"
                    text: "All scenes"
                    onClicked: view.openSection(6)
                }
            }
            Flow {
                Layout.fillWidth: true
                spacing: 10
                Repeater {
                    model: App.scenes
                    delegate: LumenButton {
                        required property string sceneId
                        required property string name
                        required property var colors
                        readonly property bool applying: App.scenes.applying === sceneId
                        // On: one tap turns it off, the lights back as they were before it.
                        readonly property bool on: (App.hub.holds || []).some(h => h.kind === "scene" && h.sourceId === sceneId)
                        kind: on ? "primary" : "normal"
                        implicitHeight: 48
                        leftPadding: 18
                        rightPadding: 20
                        text: applying ? name + " · " + App.scenes.applyDone + "/" + App.scenes.applyTotal : name
                        enabled: App.scenes.applying === "" || applying
                        onClicked: on ? App.hub.sceneOff(sceneId) : App.scenes.apply(sceneId)
                        Accessible.name: (on ? "Turn off scene " : "Run scene ") + name
                    }
                }
            }
        }
    }

    TimerSetPopup { id: timerPopup }

    // A system at a glance: its name, the one number that matters, a line under it. Tap to open.
    component SystemTile: AbstractButton {
        id: tile

        property string title
        property string glyph
        property int section
        property string value
        property string detail
        property string warning
        property string note
        property color glow: "transparent"

        Layout.fillWidth: true
        Layout.preferredHeight: view.narrow ? 150 : 168
        focusPolicy: Qt.StrongFocus
        Accessible.name: title + ": " + value + ", " + detail
        onClicked: view.openSection(section)

        background: Rectangle {
            radius: Theme.radiusLg
            color: tile.down ? Theme.raised : Theme.alpha(Theme.surface, 0.92)
            border.color: tile.hovered ? Theme.lineStrong : Theme.line
            clip: true
            // The system's own light: the brightest lamp, the furnace, the TV.
            Rectangle {
                visible: tile.glow.a > 0
                width: parent.width * 1.2
                height: width
                radius: width / 2
                x: -width * 0.35
                y: -height * 0.55
                opacity: 0.16
                gradient: Gradient {
                    GradientStop { position: 0; color: tile.glow }
                    GradientStop { position: 1; color: "transparent" }
                }
            }
            FocusRing { target: tile; radius: Theme.radiusLg }
        }

        contentItem: Item {
            Row {
                spacing: 8
                Icon {
                    size: 18
                    path: tile.glyph
                    color: Theme.muted
                    anchors.verticalCenter: parent.verticalCenter
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: tile.title.toUpperCase()
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.weight: Font.Medium
                    font.letterSpacing: 1.4
                }
            }
            // Every tile's number sits at the same height, whatever lines follow it: the height that leaves
            // room for two lines under it (Climate's "…outside", Lights' warning), so a row reads across.
            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.topMargin: Math.max(0, parent.height - (valueText.implicitHeight + 2 * detailText.implicitHeight + 2 * spacing))
                spacing: 2
                Text {
                    id: valueText
                    text: tile.value
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: 34
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
                Text {
                    id: detailText
                    width: parent.width
                    elide: Text.ElideRight
                    text: tile.detail
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }
                Text {
                    visible: tile.note !== ""
                    width: parent.width
                    elide: Text.ElideRight
                    text: tile.note
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }
                Text {
                    visible: tile.warning !== ""
                    width: parent.width
                    elide: Text.ElideRight
                    text: tile.warning
                    color: Theme.crit
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeMeta
                }
            }
        }
        padding: 18
    }
}
