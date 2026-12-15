import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Remote: the AV receiver Lumen Hub keeps a connection to (a Denon AVR). Power, volume, mute, the
// input and the sound mode. What shows is what the receiver last reported, whoever changed it (its
// own remote too); a button asks the hub, over DDS, and the receiver's answer redraws it. The hub's
// web page has the same Remote.
Flickable {
    id: view

    property bool narrow: false
    readonly property var receivers: App.hub.receivers

    contentWidth: width
    contentHeight: column.implicitHeight + topMargin + bottomMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    readonly property var modeNames: ({ MOVIE: "Movie", MUSIC: "Music", GAME: "Game", DIRECT: "Direct",
                                        STEREO: "Stereo", AUTO: "Auto" })

    // "MULTI CH IN" -> "Multi Ch In".
    function titleCase(text) {
        return text.toLowerCase().replace(/\b[a-z]/g, c => c.toUpperCase())
    }

    function volumeText(v) {
        return Number.isInteger(v) ? String(v) : v.toFixed(1)
    }

    ColumnLayout {
        id: column
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 1000)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 24

        Column {
            Layout.fillWidth: true
            spacing: 4
            Text {
                text: "AV RECEIVER · THROUGH LUMEN HUB"
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeEyebrow
                font.letterSpacing: 1.4
            }
            Text {
                text: "Remote"
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: view.narrow ? 32 : Theme.sizeH1
                font.weight: Font.DemiBold
                font.letterSpacing: -0.8
            }
        }

        // Nothing to show: say why.
        Panel {
            Layout.fillWidth: true
            visible: view.receivers.length === 0
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: !App.hub.enabled
                      ? "The Remote works through Lumen Hub. Turn on Settings › Lumen Hub to use it."
                      : !App.hub.connected
                      ? "The Remote works through Lumen Hub. It will show here as soon as Lumen can reach the hub."
                      : "Lumen Hub has no receiver set up. Put its address in the hub's config.json as "
                        + "\"receiverAddress\" and restart the hub."
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeBody
            }
        }

        Repeater {
            model: view.receivers

            delegate: Rectangle {
                id: card

                required property var modelData
                readonly property var r: modelData
                readonly property bool live: r.connected && r.power
                readonly property var current: r.sources.find(s => s.code === r.input)

                Layout.fillWidth: true
                implicitHeight: body.implicitHeight + 44
                radius: Theme.radiusLg
                color: Theme.alpha(Theme.surface, 0.92)
                border.color: Theme.line

                ColumnLayout {
                    id: body
                    x: 22
                    y: 22
                    width: parent.width - 44
                    spacing: 22

                    // Name, what it's doing, and power.
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 14
                        Column {
                            Layout.fillWidth: true
                            spacing: 3
                            Text {
                                width: parent.width
                                elide: Text.ElideRight
                                text: card.r.name
                                color: Theme.text
                                font.family: Theme.fontDisplay
                                font.pixelSize: Theme.sizeH2
                                font.weight: Font.DemiBold
                            }
                            Text {
                                width: parent.width
                                wrapMode: Text.Wrap
                                text: !card.r.connected
                                      ? (App.hub.connected ? "Lumen Hub can't reach it at " + card.r.address + ". Trying again…"
                                                           : "Lumen can't reach Lumen Hub.")
                                      : !card.r.power ? "Standby"
                                      : [card.current ? card.current.name : card.r.input,
                                         card.r.soundMode ? view.titleCase(card.r.soundMode) : ""].filter(t => t).join(" · ")
                                color: card.r.connected ? Theme.muted : Theme.crit
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeSmall
                            }
                        }
                        RoundButton {
                            id: power
                            size: 52
                            enabled: card.r.connected
                            lit: card.r.power
                            accessibleName: card.r.power ? "Turn off" : "Turn on"
                            iconPath: "M12 3v9M6.3 6.3a8 8 0 1 0 11.4 0"
                            onClicked: App.hub.receiverPower(card.r.id, !card.r.power)
                        }
                    }

                    // Volume: the number, then down, the slider, up and mute.
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        opacity: card.live ? 1 : 0.45
                        RowLayout {
                            spacing: 12
                            Text {
                                text: "VOLUME"
                                color: Theme.muted
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeEyebrow
                                font.letterSpacing: 1.4
                                Layout.alignment: Qt.AlignBaseline
                            }
                            Text {
                                text: view.volumeText(volume.pressed ? Math.round(volume.value * 2) / 2 : card.r.volume)
                                color: Theme.text
                                font.family: Theme.fontDisplay
                                font.pixelSize: 40
                                font.weight: Font.DemiBold
                                font.letterSpacing: -0.8
                                font.features: { "tnum": 1 }
                                Layout.alignment: Qt.AlignBaseline
                            }
                            Text {
                                visible: card.r.mute
                                text: "Muted"
                                color: Theme.crit
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeSmall
                                font.weight: Font.DemiBold
                                Layout.alignment: Qt.AlignBaseline
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            RoundButton {
                                size: 40
                                enabled: card.live
                                label: "−"
                                accessibleName: "Volume down"
                                onClicked: App.hub.receiverStep(card.r.id, -1)
                            }
                            LumenSlider {
                                id: volume
                                Layout.fillWidth: true
                                enabled: card.live
                                from: 0
                                to: card.r.maxVolume
                                stepSize: 0.5
                                target: card.r.volume
                                Accessible.name: "Volume"
                                onPreview: v => App.hub.receiverVolume(card.r.id, Math.round(v * 2) / 2)
                                onCommit: v => App.hub.receiverVolume(card.r.id, Math.round(v * 2) / 2)
                            }
                            RoundButton {
                                size: 40
                                enabled: card.live
                                label: "+"
                                accessibleName: "Volume up"
                                onClicked: App.hub.receiverStep(card.r.id, 1)
                            }
                            RoundButton {
                                size: 40
                                enabled: card.live
                                warn: card.r.mute
                                accessibleName: card.r.mute ? "Unmute" : "Mute"
                                iconPath: card.r.mute ? "M4 9v6h4l5 4V5L8 9H4zM17 9l4 6M21 9l-4 6"
                                                      : "M4 9v6h4l5 4V5L8 9H4zM16.5 8.5a5 5 0 0 1 0 7M19 6a8.5 8.5 0 0 1 0 12"
                                onClicked: App.hub.receiverMute(card.r.id, !card.r.mute)
                            }
                        }
                    }

                    // Inputs, with the names set on the receiver.
                    Column {
                        Layout.fillWidth: true
                        spacing: 10
                        opacity: card.live ? 1 : 0.45
                        Text {
                            text: "INPUT"
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeEyebrow
                            font.letterSpacing: 1.4
                        }
                        GridLayout {
                            width: parent.width
                            columns: Math.max(2, Math.floor((width + 8) / (view.narrow ? 140 : 150)))
                            rowSpacing: 8
                            columnSpacing: 8
                            Repeater {
                                model: card.r.sources
                                delegate: AbstractButton {
                                    id: input
                                    required property var modelData
                                    readonly property bool chosen: modelData.code === card.r.input
                                    // Equal columns, whatever the names' lengths.
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 100
                                    Layout.minimumWidth: 0
                                    implicitHeight: 44
                                    enabled: card.live
                                    focusPolicy: Qt.StrongFocus
                                    Accessible.name: modelData.name
                                    onClicked: App.hub.receiverInput(card.r.id, modelData.code)
                                    background: Rectangle {
                                        radius: Theme.radiusMd
                                        color: input.chosen ? Theme.accentWash : input.down ? Theme.line : "transparent"
                                        border.color: input.chosen ? Theme.accent : input.hovered ? Theme.lineHover : Theme.lineStrong
                                        FocusRing { target: input; radius: Theme.radiusMd }
                                    }
                                    contentItem: Text {
                                        leftPadding: 14
                                        rightPadding: 10
                                        verticalAlignment: Text.AlignVCenter
                                        elide: Text.ElideRight
                                        text: input.modelData.name
                                        color: input.chosen ? Theme.accent : Theme.text
                                        font.family: Theme.fontBody
                                        font.pixelSize: Theme.sizeBody
                                    }
                                }
                            }
                        }
                    }

                    // Sound modes: the ones a receiver takes as a choice; the reported mode can be
                    // more particular ("DOLBY ATMOS"), shown above.
                    Column {
                        Layout.fillWidth: true
                        spacing: 10
                        opacity: card.live ? 1 : 0.45
                        Text {
                            text: "SOUND MODE"
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeEyebrow
                            font.letterSpacing: 1.4
                        }
                        Flow {
                            width: parent.width
                            spacing: 8
                            Repeater {
                                model: App.hub.soundModes
                                delegate: Chip {
                                    required property string modelData
                                    enabled: card.live
                                    text: view.modeNames[modelData] || view.titleCase(modelData)
                                    selected: (card.r.soundMode || "").startsWith(modelData)
                                    onClicked: App.hub.receiverSoundMode(card.r.id, modelData)
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // A round button with an icon or a character; `lit` glows amber (power on), `warn` red (muted).
    component RoundButton: AbstractButton {
        id: round

        property real size: 40
        property bool lit: false
        property bool warn: false
        property string iconPath: ""
        property string label: ""
        property string accessibleName: ""

        implicitWidth: size
        implicitHeight: size
        focusPolicy: Qt.StrongFocus
        Accessible.name: accessibleName
        ToolTip.visible: hovered && accessibleName !== ""
        ToolTip.text: accessibleName
        ToolTip.delay: 600
        opacity: enabled ? 1 : 0.45

        readonly property color ink: lit ? Theme.accent : warn ? Theme.crit : Theme.text

        background: Rectangle {
            radius: width / 2
            color: round.lit ? Theme.accentWash : round.down ? Theme.line : Theme.raised
            border.color: round.lit ? Theme.accent : round.warn ? Theme.crit : round.hovered ? Theme.lineHover : Theme.lineStrong
            FocusRing { target: round; radius: width / 2 }
        }
        contentItem: Item {
            Icon {
                visible: round.iconPath !== ""
                anchors.centerIn: parent
                path: round.iconPath
                color: round.ink
                size: round.size > 44 ? 24 : 18
            }
            Text {
                visible: round.label !== ""
                anchors.centerIn: parent
                text: round.label
                color: round.ink
                font.family: Theme.fontBody
                font.pixelSize: 20
            }
        }
    }
}
