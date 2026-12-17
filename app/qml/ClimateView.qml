import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Climate: the Nest thermostats Lumen Hub reaches. What shows is what Nest last reported; a change
// asks the hub, over DDS, and Nest's answer redraws it. Signing the hub in to Nest happens on the
// hub's web page (it takes a browser sign-in), so this only says where.
Flickable {
    id: view

    property bool narrow: false
    readonly property var thermostats: App.hub.thermostats
    // A run of +/- presses sends once, this long after the last.
    property int sendDelayMs: 700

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
                // Set here, not yet sent: { target } or { low, high } in the thermostat's scale.
                property var held: ({})

                function value(which) {
                    return held[which] !== undefined ? held[which]
                         : view.shown(t, which === "target" ? t.target : which === "low" ? t.targetLow : t.targetHigh)
                }
                function nudge(which, direction) {
                    const h = Object.assign({}, held)
                    h[which] = value(which) + direction * (t.scale === "F" ? 1 : 0.5)
                    held = h
                    send.restart()
                }

                Timer {
                    id: send
                    interval: view.sendDelayMs
                    onTriggered: {
                        if (card.held.target !== undefined)
                            App.hub.thermostatTarget(card.t.id, view.toCelsius(card.t, card.held.target))
                        else
                            App.hub.thermostatRange(card.t.id, view.toCelsius(card.t, card.value("low")),
                                                    view.toCelsius(card.t, card.value("high")))
                        card.held = ({})
                    }
                }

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
                                        onClicked: card.nudge(modelData[0], -1)
                                    }
                                    Text {
                                        width: 70
                                        anchors.verticalCenter: parent.verticalCenter
                                        horizontalAlignment: Text.AlignHCenter
                                        text: view.degrees(card.value(modelData[0]))
                                        color: card.held[modelData[0]] !== undefined ? Theme.accent : Theme.text
                                        font.family: Theme.fontDisplay
                                        font.pixelSize: 30
                                        font.weight: Font.DemiBold
                                    }
                                    RoundButton {
                                        size: 40
                                        enabled: card.t.online
                                        label: "+"
                                        accessibleName: "Raise"
                                        onClicked: card.nudge(modelData[0], 1)
                                    }
                                }
                            }
                        }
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
