import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Media: the TVs (a Samsung, an Apple TV) and the AV receiver (a Denon AVR) Lumen Hub keeps connections to. The
// TV: power, pairing, its apps, a d-pad, playback, volume and inputs. The receiver: power, volume,
// mute, the input and the sound mode. What shows is what each last reported, whoever changed it
// (their own remotes too); a button asks the hub, over DDS, and the answer redraws it. The hub's
// web page has the same Remote.
Flickable {
    id: view

    property bool narrow: false
    readonly property var receivers: App.hub.receivers
    readonly property var tvs: App.hub.tvs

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
                text: "TV, APPLE TV AND RECEIVER · THROUGH LUMEN HUB"
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeEyebrow
                font.letterSpacing: 1.4
            }
            Text {
                text: "Media"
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
            visible: view.receivers.length === 0 && view.tvs.length === 0
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: !App.hub.enabled
                      ? "The Remote works through Lumen Hub. Turn on Settings › Lumen Hub to use it."
                      : !App.hub.connected
                      ? "The Remote works through Lumen Hub. It will show here as soon as Lumen can reach the hub."
                      : "Lumen Hub has no TV or receiver set up. Put their addresses in the hub's config.json "
                        + "as \"tvAddress\" and \"receiverAddress\" and restart the hub."
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeBody
            }
        }

        // The TV.
        Repeater {
            model: view.tvs

            delegate: Rectangle {
                id: tv

                required property var modelData
                readonly property var t: modelData
                readonly property bool paired: t.pairing === "paired"
                readonly property bool apple: t.kind === "appletv"
                readonly property bool on: t.power === "on"
                readonly property bool live: t.connected
                readonly property var showing: t.apps.find(a => a.id === t.app)

                function key(name) { App.hub.tvKey(t.id, name) }

                Layout.fillWidth: true
                implicitHeight: tvBody.implicitHeight + 44
                radius: Theme.radiusLg
                color: Theme.alpha(Theme.surface, 0.92)
                border.color: Theme.line

                ColumnLayout {
                    id: tvBody
                    x: 22
                    y: 22
                    width: parent.width - 44
                    spacing: 22

                    // Name, what it's showing, and power.
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 14
                        Column {
                            Layout.fillWidth: true
                            spacing: 3
                            Text {
                                width: parent.width
                                elide: Text.ElideRight
                                text: tv.t.name
                                color: Theme.text
                                font.family: Theme.fontDisplay
                                font.pixelSize: Theme.sizeH2
                                font.weight: Font.DemiBold
                            }
                            Text {
                                width: parent.width
                                wrapMode: Text.Wrap
                                text: !App.hub.connected ? "Lumen can't reach Lumen Hub."
                                      : tv.t.power === "off"
                                      ? (tv.t.canWake ? "Off" : "Off. Once the hub has seen it on, it can turn it on too.")
                                      : tv.t.power === "standby" ? "Standby"
                                      : tv.showing ? "On · " + tv.showing.name : "On"
                                color: App.hub.connected ? Theme.muted : Theme.crit
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeSmall
                            }
                        }
                        RoundButton {
                            size: 52
                            enabled: App.hub.connected
                                     && (tv.apple || tv.on ? tv.live : (tv.t.canWake || (tv.t.power === "standby" && tv.paired)))
                            lit: tv.on
                            accessibleName: tv.on ? "Turn off" : "Turn on"
                            iconPath: "M12 3v9M6.3 6.3a8 8 0 1 0 11.4 0"
                            onClicked: App.hub.tvPower(tv.t.id, !tv.on)
                        }
                    }

                    // Not paired yet: the TV has to allow the hub first.
                    Rectangle {
                        Layout.fillWidth: true
                        visible: !tv.paired
                        implicitHeight: pairRow.implicitHeight + 28
                        radius: Theme.radiusMd
                        color: "transparent"
                        border.color: Theme.lineStrong
                        RowLayout {
                            id: pairRow
                            x: 16
                            y: 14
                            width: parent.width - 32
                            spacing: 16
                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                text: tv.apple
                                      ? (tv.t.pairing === "pairing"
                                         ? (tv.t.waitingForPin ? "Type the 4-digit code the Apple TV shows." : "Asking the Apple TV…")
                                         : tv.t.pairing === "denied"
                                         ? "Pairing didn't work" + (tv.t.error ? ": " + tv.t.error : ".")
                                         : "Lumen Hub isn't paired with this Apple TV yet. With it on, choose Pair; it "
                                           + "shows a code to type here.")
                                      : tv.t.pairing === "pairing"
                                      ? "Look at the TV: it's asking whether to allow Lumen Hub. Choose Allow."
                                      : tv.t.pairing === "denied"
                                      ? "The TV didn't allow Lumen Hub, or nobody answered in time."
                                      : "Lumen Hub isn't paired with this TV yet. With the TV on, choose Pair, then "
                                        + "choose Allow on the TV."
                                color: tv.t.pairing === "denied" ? Theme.crit : Theme.muted
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeBody
                            }
                            // The Apple TV's code.
                            LumenField {
                                id: pin
                                visible: tv.apple && tv.t.pairing === "pairing" && tv.t.waitingForPin
                                Layout.preferredWidth: 96
                                placeholderText: "0000"
                                maximumLength: 4
                                inputMethodHints: Qt.ImhDigitsOnly
                                validator: RegularExpressionValidator { regularExpression: /[0-9]{0,4}/ }
                                onAccepted: if (text.length === 4) App.hub.tvPin(tv.t.id, text)
                            }
                            LumenButton {
                                visible: pin.visible
                                enabled: pin.text.length === 4
                                kind: "primary"
                                text: "Pair"
                                onClicked: App.hub.tvPin(tv.t.id, pin.text)
                            }
                            LumenButton {
                                visible: tv.t.pairing !== "pairing"
                                enabled: App.hub.connected && (tv.apple || tv.on)
                                kind: "primary"
                                text: tv.t.pairing === "denied" ? "Try again" : "Pair"
                                onClicked: App.hub.tvPair(tv.t.id)
                            }
                        }
                    }

                    // Apps it has, of those the hub knows; the one on screen is lit.
                    Column {
                        Layout.fillWidth: true
                        visible: tv.paired && tv.t.apps.length > 0
                        spacing: 10
                        opacity: tv.live ? 1 : 0.45
                        Text {
                            text: "APPS"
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
                                model: tv.t.apps
                                delegate: AbstractButton {
                                    id: app
                                    required property var modelData
                                    readonly property bool chosen: modelData.id === tv.t.app
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 100
                                    Layout.minimumWidth: 0
                                    implicitHeight: 44
                                    enabled: App.hub.connected && (tv.apple ? tv.live : tv.on)
                                    focusPolicy: Qt.StrongFocus
                                    Accessible.name: modelData.name
                                    onClicked: App.hub.tvApp(tv.t.id, modelData.id)
                                    background: Rectangle {
                                        radius: Theme.radiusMd
                                        color: app.chosen ? Theme.accentWash : app.down ? Theme.line : "transparent"
                                        border.color: app.chosen ? Theme.accent : app.hovered ? Theme.lineHover : Theme.lineStrong
                                        FocusRing { target: app; radius: Theme.radiusMd }
                                    }
                                    contentItem: Text {
                                        leftPadding: 14
                                        rightPadding: 10
                                        verticalAlignment: Text.AlignVCenter
                                        elide: Text.ElideRight
                                        text: app.modelData.name
                                        color: app.chosen ? Theme.accent : Theme.text
                                        font.family: Theme.fontBody
                                        font.pixelSize: Theme.sizeBody
                                    }
                                }
                            }
                        }
                    }

                    // The remote: a d-pad, then Back, Home, Menu; playback; volume.
                    Flow {
                        Layout.fillWidth: true
                        visible: tv.paired
                        spacing: 36
                        opacity: tv.live ? 1 : 0.45

                        Grid {
                            columns: 3
                            spacing: 6
                            Item { width: 56; height: 56 }
                            RoundButton { size: 56; enabled: tv.live; accessibleName: "Up"; iconPath: "M6 15l6-6 6 6"; onClicked: tv.key("up") }
                            Item { width: 56; height: 56 }
                            RoundButton { size: 56; enabled: tv.live; accessibleName: "Left"; iconPath: "M15 6l-6 6 6 6"; onClicked: tv.key("left") }
                            RoundButton { size: 56; enabled: tv.live; lit: true; accessibleName: "OK"; label: "OK"; onClicked: tv.key("select") }
                            RoundButton { size: 56; enabled: tv.live; accessibleName: "Right"; iconPath: "M9 6l6 6-6 6"; onClicked: tv.key("right") }
                            Item { width: 56; height: 56 }
                            RoundButton { size: 56; enabled: tv.live; accessibleName: "Down"; iconPath: "M6 9l6 6 6-6"; onClicked: tv.key("down") }
                            Item { width: 56; height: 56 }
                        }

                        Column {
                            spacing: 10
                            Row {
                                spacing: 8
                                RoundButton { size: 48; enabled: tv.live; accessibleName: "Back"; iconPath: "M9 14L4 9l5-5M4 9h10a6 6 0 0 1 0 12h-3"; onClicked: tv.key("back") }
                                RoundButton { size: 48; enabled: tv.live; accessibleName: "Home"; iconPath: "M3 11l9-7 9 7M5 10v10h5v-6h4v6h5V10"; onClicked: tv.key("home") }
                                RoundButton { size: 48; enabled: tv.live; accessibleName: "Settings menu"; iconPath: "M4 7h16M4 12h16M4 17h16"; onClicked: tv.key("menu") }
                            }
                            Row {
                                spacing: 8
                                RoundButton { visible: !tv.apple; size: 48; enabled: tv.live; accessibleName: "Rewind"; iconPath: "M11 6l-7 6 7 6zM20 6l-7 6 7 6z"; onClicked: tv.key("rewind") }
                                RoundButton { visible: tv.apple; size: 48; enabled: tv.live; accessibleName: "Play or pause"; iconPath: "M7 5l12 7-12 7z"; onClicked: tv.key("playPause") }
                                RoundButton { visible: !tv.apple; size: 48; enabled: tv.live; accessibleName: "Play"; iconPath: "M7 5l12 7-12 7z"; onClicked: tv.key("play") }
                                RoundButton { visible: !tv.apple; size: 48; enabled: tv.live; accessibleName: "Pause"; iconPath: "M8 5v14M16 5v14"; onClicked: tv.key("pause") }
                                RoundButton { visible: !tv.apple; size: 48; enabled: tv.live; accessibleName: "Fast forward"; iconPath: "M13 6l7 6-7 6zM4 6l7 6-7 6z"; onClicked: tv.key("forward") }
                            }
                            Row {
                                spacing: 8
                                RoundButton { size: 48; enabled: tv.live; accessibleName: "Volume down"; label: "−"; onClicked: tv.key("volumeDown") }
                                RoundButton { visible: !tv.apple; size: 48; enabled: tv.live; accessibleName: "Mute"; iconPath: "M4 9v6h4l5 4V5L8 9H4zM17 9l4 6M21 9l-4 6"; onClicked: tv.key("mute") }
                                RoundButton { size: 48; enabled: tv.live; accessibleName: "Volume up"; label: "+"; onClicked: tv.key("volumeUp") }
                            }
                        }
                    }

                    // Inputs, and forgetting the pairing.
                    RowLayout {
                        Layout.fillWidth: true
                        visible: tv.paired
                        spacing: 12
                        Column {
                            Layout.fillWidth: true
                            visible: !tv.apple
                            spacing: 10
                            opacity: tv.live ? 1 : 0.45
                            Text {
                                text: "INPUT"
                                color: Theme.muted
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeEyebrow
                                font.letterSpacing: 1.4
                            }
                            Flow {
                                width: parent.width
                                spacing: 8
                                Repeater {
                                    // The TV goes to HDMI, and on to the next HDMI pressed again.
                                    model: ["HDMI"]
                                    delegate: Chip {
                                        required property string modelData
                                        enabled: tv.live
                                        text: modelData
                                        onClicked: App.hub.tvInput(tv.t.id, modelData)
                                    }
                                }
                            }
                        }
                        LumenButton {
                            Layout.alignment: Qt.AlignBottom
                            kind: "ghost"
                            enabled: App.hub.connected
                            text: "Forget pairing"
                            onClicked: App.hub.tvForget(tv.t.id)
                        }
                    }
                }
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
}
