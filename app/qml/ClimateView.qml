import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Climate: the Nest thermostats Lumen Hub reaches. What shows is what Nest last reported; a change
// asks the hub, over DDS, and Nest's answer redraws it. A temperature being set shows as set (in the
// accent colour): first while +/- presses gather, then, sent, until Nest reports it. Signing the hub in to Nest happens on the
// hub's web page (it takes a browser sign-in), so this only says where.
Flickable {
    id: view

    property bool narrow: false
    readonly property var thermostats: App.hub.thermostats
    // A run of +/- presses sends once, this long after the last.
    property int sendDelayMs: 700
    // Pressed, not yet sent: { "<thermostat id>": { target } or { low, high } } in its scale. Kept
    // here, not on a card, so a redraw of the cards mid-run loses nothing.
    property var held: ({})

    function thermostat(id) { return thermostats.find(t => t.id === id) }
    // What a setpoint shows, in the thermostat's scale: pressed, else asked for, else reported.
    function value(t, which) {
        const h = held[t.id]
        if (h && h[which] !== undefined)
            return h[which]
        const want = t[which === "target" ? "wantTarget" : which === "low" ? "wantLow" : "wantHigh"]
        if (want !== undefined)
            return shown(t, want)
        return shown(t, which === "target" ? t.target : which === "low" ? t.targetLow : t.targetHigh)
    }
    function setting(t, which) {
        return (held[t.id] && held[t.id][which] !== undefined)
               || t[which === "target" ? "wantTarget" : which === "low" ? "wantLow" : "wantHigh"] !== undefined
    }
    function nudge(t, which, direction) {
        const all = Object.assign({}, held)
        const h = Object.assign({}, all[t.id] || {})
        h[which] = value(t, which) + direction * (t.scale === "F" ? 1 : 0.5)
        all[t.id] = h
        held = all
        send.restart()
    }

    Timer {
        id: send
        interval: view.sendDelayMs
        onTriggered: view.sendHeld()
    }
    // Climate is let go when another screen opens: what was pressed and not yet sent goes now.
    Component.onDestruction: if (send.running) {
        send.stop()
        sendHeld()
    }
    function sendHeld() {
        const all = view.held
        view.held = ({})
        for (const id in all) {
            const t = view.thermostat(id)
            if (!t)
                continue
            const h = all[id]
            if (h.target !== undefined)
                App.hub.thermostatTarget(id, view.toCelsius(t, h.target))
            else
                App.hub.thermostatRange(id, view.toCelsius(t, h.low !== undefined ? h.low : view.value(t, "low")),
                                        view.toCelsius(t, h.high !== undefined ? h.high : view.value(t, "high")))
        }
    }

    contentWidth: width
    contentHeight: column.implicitHeight + topMargin + bottomMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    // Nest keeps °C; each thermostat says how it shows them.
    function shown(t, c) { return t.scale === "F" ? Math.round(c * 9 / 5 + 32) : Math.round(c * 2) / 2 }
    function toCelsius(t, v) { return t.scale === "F" ? Math.round((v - 32) * 5 / 9 * 10) / 10 : v }
    function degrees(v) { return (Number.isInteger(v) ? String(v) : v.toFixed(1)) + "°" }

    ColumnLayout {
        id: column
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 1000)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 24

        Column {
            Layout.fillWidth: true
            spacing: 4
            Text {
                text: "INDOOR AND OUTDOOR · THROUGH LUMEN HUB"
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeEyebrow
                font.letterSpacing: 1.4
            }
            Text {
                text: "Climate"
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: view.narrow ? 32 : Theme.sizeH1
                font.weight: Font.DemiBold
                font.letterSpacing: -0.8
            }
        }

        Heading { text: "INDOOR" }

        Panel {
            Layout.fillWidth: true
            visible: view.thermostats.length === 0
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: !App.hub.enabled
                      ? "Climate works through Lumen Hub. Turn on Settings › Lumen Hub to use it."
                      : !App.hub.connected
                      ? "Climate works through Lumen Hub. Your thermostats will show here as soon as Lumen can reach the hub."
                      : "No thermostats yet. Connect Nest on the hub's web page: Climate, at https://"
                        + (App.hub.address || "the hub's address") + ":56780/#climate."
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeBody
            }
        }

        Repeater {
            model: view.thermostats

            delegate: Rectangle {
                id: card

                required property var modelData
                readonly property var t: modelData
                readonly property color glow: t.heating ? "#ff8c50" : t.cooling ? Theme.info : "transparent"
                Layout.fillWidth: true
                implicitHeight: body.implicitHeight + 44
                radius: Theme.radiusLg
                color: Theme.alpha(Theme.surface, 0.92)
                border.color: t.heating || t.cooling ? Theme.alpha(glow, 0.4) : Theme.line

                ColumnLayout {
                    id: body
                    x: 22
                    y: 22
                    width: parent.width - 44
                    spacing: 20

                    RowLayout {
                        Layout.fillWidth: true
                        Column {
                            Layout.fillWidth: true
                            spacing: 3
                            Text {
                                text: card.t.name
                                color: Theme.text
                                font.family: Theme.fontDisplay
                                font.pixelSize: Theme.sizeH2
                                font.weight: Font.DemiBold
                            }
                            Text {
                                text: [!card.t.online ? "Not reachable" : card.t.heating ? "Heating" : card.t.cooling ? "Cooling"
                                       : card.t.mode === "off" ? "Off" : card.t.eco ? "Eco" : "Idle",
                                       card.t.humidity >= 0 ? Math.round(card.t.humidity) + "% humidity" : ""].filter(s => s).join(" · ")
                                color: !card.t.online ? Theme.crit : card.t.heating || card.t.cooling ? card.glow : Theme.muted
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeSmall
                            }
                        }
                    }

                    RowLayout {
                        spacing: 12
                        Text {
                            text: "INSIDE NOW"
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeEyebrow
                            font.letterSpacing: 1.4
                            Layout.alignment: Qt.AlignBaseline
                        }
                        Text {
                            text: view.degrees(view.shown(card.t, card.t.temperature))
                            color: Theme.text
                            font.family: Theme.fontDisplay
                            font.pixelSize: 40
                            font.weight: Font.DemiBold
                            font.letterSpacing: -0.8
                            Layout.alignment: Qt.AlignBaseline
                        }
                    }

                    Text {
                        visible: card.t.eco && card.t.mode !== "off"
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: "Eco temperatures are in force. Turn eco off to set a temperature."
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }

                    // The target, or heat and cool in heat-cool.
                    Flow {
                        Layout.fillWidth: true
                        visible: card.t.mode !== "off" && !card.t.eco
                        spacing: 28
                        Repeater {
                            model: card.t.mode === "heat-cool" ? [["low", "HEAT TO"], ["high", "COOL TO"]]
                                                                : [["target", card.t.mode === "cool" ? "COOL TO" : "HEAT TO"]]
                            delegate: Column {
                                required property var modelData
                                spacing: 8
                                Text {
                                    text: modelData[1]
                                    color: Theme.muted
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.sizeEyebrow
                                    font.letterSpacing: 1.4
                                }
                                Row {
                                    spacing: 14
                                    RoundButton {
                                        size: 40
                                        enabled: card.t.online
                                        label: "−"
                                        accessibleName: "Lower"
                                        onClicked: view.nudge(card.t, modelData[0], -1)
                                    }
                                    Text {
                                        width: 70
                                        anchors.verticalCenter: parent.verticalCenter
                                        horizontalAlignment: Text.AlignHCenter
                                        text: view.degrees(view.value(card.t, modelData[0]))
                                        color: view.setting(card.t, modelData[0]) ? Theme.accent : Theme.text
                                        font.family: Theme.fontDisplay
                                        font.pixelSize: 30
                                        font.weight: Font.DemiBold
                                    }
                                    RoundButton {
                                        size: 40
                                        enabled: card.t.online
                                        label: "+"
                                        accessibleName: "Raise"
                                        onClicked: view.nudge(card.t, modelData[0], 1)
                                    }
                                }
                            }
                        }
                    }

                    // Sent and waiting, or sent and never reported.
                    Text {
                        readonly property bool waiting: card.t.wantTarget !== undefined || card.t.wantLow !== undefined
                        visible: card.t.mode !== "off" && !card.t.eco && (waiting || card.t.unconfirmed === true)
                                 && !view.held[card.t.id]
                        Layout.fillWidth: true
                        Layout.topMargin: -10
                        wrapMode: Text.Wrap
                        text: waiting ? "Asked · waiting for the thermostat to confirm"
                                      : "The thermostat didn't confirm the change. This is what it reports."
                        color: waiting ? Theme.muted : Theme.warn
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }

                    Column {
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            text: "MODE"
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeEyebrow
                            font.letterSpacing: 1.4
                        }
                        Flow {
                            width: parent.width
                            spacing: 8
                            Repeater {
                                model: [["off", "Off"]].concat(card.t.canHeat ? [["heat", "Heat"]] : [])
                                                       .concat(card.t.canCool ? [["cool", "Cool"]] : [])
                                                       .concat(card.t.canHeat && card.t.canCool ? [["heat-cool", "Heat · Cool"]] : [])
                                delegate: Chip {
                                    required property var modelData
                                    enabled: card.t.online
                                    text: modelData[1]
                                    selected: card.t.mode === modelData[0]
                                    onClicked: App.hub.thermostatMode(card.t.id, modelData[0])
                                }
                            }
                            Chip {
                                enabled: card.t.online
                                text: "Eco"
                                selected: card.t.eco
                                onClicked: App.hub.thermostatEco(card.t.id, !card.t.eco)
                            }
                        }
                    }
                }
            }
        }
    
        Heading { text: "OUTDOOR" }
        // The weather where the house is, and any other areas added; swipe between them.
        WeatherCard {
            Layout.fillWidth: true
            narrow: view.narrow
        }
    }

    component Heading: Text {
        color: Theme.muted
        font.family: Theme.fontBody
        font.pixelSize: Theme.sizeEyebrow
        font.weight: Font.Medium
        font.letterSpacing: 1.4
    }
}
