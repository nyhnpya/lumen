import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Media: one remote for each thing to watch, and for each TV (a Samsung, an Apple TV) and AV receiver (a Denon AVR)
// Lumen Hub keeps connections to that isn't part of one, with a drop-down to choose which. A watch is a room's TV made
// of parts (the Apple TV picks what's on, the Samsung shows it, the Denon makes the sound): one power button turns
// all of it on or off, the buttons go to the Apple TV and the volume to whatever makes the sound. The hub works out
// which parts from its wiring (engineering, kept on the hub) and whether it's on from what each part reports. A TV's remote is a touch surface, as the iPhone's Apple TV remote is: swipe
// to move (keep going to move further), tap to select; then Back, Home and Menu, playback and volume, in the same
// place for each TV. A receiver's: power, volume, mute, its inputs and sound modes. What shows is what each last
// reported, whoever changed it (their own remotes too); a button asks the hub, over DDS, and the answer redraws it.
// The hub's web page has a Remote too.
Flickable {
    id: view

    property bool narrow: false
    readonly property var receivers: App.hub.receivers
    readonly property var tvs: App.hub.tvs
    readonly property var watches: App.hub.watches
    // The devices that are parts of a watch: used through it, not on their own. A receiver stays on
    // its own as well, for music.
    readonly property var parts: watches.reduce((all, w) => all.concat(w.parts.map(p => p.device)), [])

    // Watches first, then the rest: { key, name, watch }, { key, name, tv } or { key, name, receiver }.
    readonly property var devices: watches.map(w => ({ key: "watch:" + w.id, name: w.name, watch: w }))
                                      .concat(tvs.filter(t => !parts.includes(t.id))
                                                 .map(t => ({ key: "tv:" + t.id, name: t.name, tv: t })))
                                      .concat(receivers.map(r => ({ key: "receiver:" + r.id, name: r.name, receiver: r })))
    readonly property int chosenIndex: Math.max(0, devices.findIndex(d => d.key === remoteSettings.device))
    readonly property var chosen: devices.length > 0 ? devices[chosenIndex] : null

    contentWidth: width
    contentHeight: column.implicitHeight + topMargin + bottomMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    Settings {
        id: remoteSettings
        category: "remote"
        property string device   // the key of the one last chosen
    }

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
        // A remote is held in a hand: no wider than a phone's, whatever the window.
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 460)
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
            visible: view.devices.length === 0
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

        // The remote.
        Rectangle {
            id: remote

            readonly property var watch: view.chosen ? view.chosen.watch || null : null
            // A watch's remote is its source's (the Apple TV), its buttons sent to the watch.
            readonly property var tv: watch ? view.tvs.find(t => t.id === watch.source) || null
                                            : view.chosen ? view.chosen.tv || null : null
            readonly property var receiver: watch ? null : view.chosen ? view.chosen.receiver || null : null

            Layout.fillWidth: true
            visible: view.chosen !== null
            implicitHeight: remoteBody.implicitHeight + 40
            radius: 28
            color: Theme.alpha(Theme.surface, 0.92)
            border.color: Theme.line

            ColumnLayout {
                id: remoteBody
                x: 20
                y: 20
                width: parent.width - 40
                spacing: 18

                // Which device, and its power.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    LumenCombo {
                        id: picker
                        Layout.fillWidth: true
                        implicitHeight: 48
                        font.pixelSize: Theme.sizeH2 - 3
                        font.weight: Font.DemiBold
                        model: view.devices
                        textRole: "name"
                        valueRole: "key"
                        shown: view.chosenIndex
                        Accessible.name: "Which device the remote controls"
                        onActivated: index => {
                            remoteSettings.device = view.devices[index].key
                            currentIndex = shown
                        }
                    }
                    Loader {
                        sourceComponent: remote.watch ? watchPower : remote.tv ? tvPower : remote.receiver ? receiverPower : null
                    }
                }

                // What it's doing.
                Text {
                    Layout.fillWidth: true
                    Layout.topMargin: -8
                    wrapMode: Text.Wrap
                    text: remote.watch ? watchStatus(remote.watch)
                          : remote.tv ? tvStatus(remote.tv) : remote.receiver ? receiverStatus(remote.receiver) : ""
                    color: !App.hub.connected || (remote.receiver && !remote.receiver.connected) ? Theme.crit : Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall

                    // On, off, or which parts aren't doing theirs.
                    function watchStatus(w) {
                        const sound = w.parts.find(p => p.device === w.sound)
                        return App.hub.loading ? "Loading…" : !App.hub.connected ? "Lumen can't reach Lumen Hub."
                               : w.state === "on" ? ["On", w.volumeKnown && sound ? sound.name + " " + view.volumeText(w.volume)
                                                                                    + (w.muted ? ", muted" : "") : ""]
                                                       .filter(t => t).join(" · ")
                               : w.state === "off" ? "Off"
                               : "Partly on: " + w.parts.map(p => p.name + " " + p.state).join(", ")
                    }
                    function tvStatus(t) {
                        const showing = t.apps.find(a => a.id === t.app)
                        return App.hub.loading ? "Loading…" : !App.hub.connected ? "Lumen can't reach Lumen Hub."
                               : t.power === "off"
                               ? (t.canWake ? "Off" : "Off. Once the hub has seen it on, it can turn it on too.")
                               : t.power === "standby" ? "Standby"
                               : showing ? "On · " + showing.name : "On"
                    }
                    function receiverStatus(r) {
                        const current = r.sources.find(s => s.code === r.input)
                        return !r.connected
                               ? (App.hub.connected ? "Lumen Hub can't reach it at " + r.address + ". Trying again…"
                                                    : "Lumen can't reach Lumen Hub.")
                               : !r.power ? "Standby"
                               : [current ? current.name : r.input,
                                  r.soundMode ? view.titleCase(r.soundMode) : ""].filter(t => t).join(" · ")
                    }
                }

                // Partly on (the Denon left on by itself): everything off, from here.
                LumenButton {
                    visible: remote.watch !== null && remote.watch.state === "partly"
                    Layout.topMargin: -8
                    kind: "ghost"
                    enabled: App.hub.connected
                    text: "Turn all of it off"
                    onClicked: App.hub.watchPower(remote.watch.id, false)
                }

                Loader {
                    Layout.fillWidth: true
                    sourceComponent: remote.tv ? tvRemote : remote.receiver ? receiverRemote : null
                }

                // A watch whose sound is a receiver: its volume and sound mode, here with the rest.
                Loader {
                    Layout.fillWidth: true
                    active: remote.watch !== null && remote.watch.volumeKnown
                    sourceComponent: watchSound
                }
            }
        }
    }

    // A watch's power button: on when every part is doing its part. Partly on, it turns the rest on.
    Component {
        id: watchPower
        RoundButton {
            readonly property var w: remote.watch
            size: 48
            enabled: App.hub.connected
            lit: w.state === "on"
            accessibleName: w.state === "on" ? "Turn off" : "Turn on"
            iconPath: "M12 3v9M6.3 6.3a8 8 0 1 0 11.4 0"
            onClicked: App.hub.watchPower(w.id, w.state !== "on")
        }
    }

    // A watch's sound, when a receiver makes it: the volume and the sound mode.
    Component {
        id: watchSound
        ColumnLayout {
            id: sound
            readonly property var w: remote.watch
            readonly property var r: view.receivers.find(x => x.id === w.sound) || null
            readonly property bool live: r !== null && r.connected && r.power
            spacing: 14
            opacity: live ? 1 : 0.45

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
                    text: view.volumeText(slider.pressed ? Math.round(slider.value * 2) / 2 : sound.w.volume)
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: 28
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                    Layout.alignment: Qt.AlignBaseline
                }
                Text {
                    visible: sound.w.muted
                    text: "Muted"
                    color: Theme.crit
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                    font.weight: Font.DemiBold
                    Layout.alignment: Qt.AlignBaseline
                }
            }
            LumenSlider {
                id: slider
                Layout.fillWidth: true
                enabled: sound.live
                from: 0
                to: sound.w.maxVolume
                stepSize: 0.5
                target: sound.w.volume
                Accessible.name: "Volume"
                onPreview: v => App.hub.watchVolume(sound.w.id, Math.round(v * 2) / 2)
                onCommit: v => App.hub.watchVolume(sound.w.id, Math.round(v * 2) / 2)
            }
            Flow {
                Layout.fillWidth: true
                visible: sound.r !== null
                spacing: 8
                Repeater {
                    model: App.hub.soundModes
                    delegate: Chip {
                        required property string modelData
                        enabled: sound.live
                        text: view.modeNames[modelData] || view.titleCase(modelData)
                        selected: sound.r !== null && (sound.r.soundMode || "").startsWith(modelData)
                        onClicked: App.hub.receiverSoundMode(sound.r.id, modelData)
                    }
                }
            }
        }
    }

    // A TV's power button.
    Component {
        id: tvPower
        RoundButton {
            readonly property var t: remote.tv
            readonly property bool on: t.power === "on"
            size: 48
            enabled: App.hub.connected
                     && (t.kind === "appletv" || on ? t.connected
                                                    : (t.canWake || (t.power === "standby" && t.pairing === "paired")))
            lit: on
            accessibleName: on ? "Turn off" : "Turn on"
            iconPath: "M12 3v9M6.3 6.3a8 8 0 1 0 11.4 0"
            onClicked: App.hub.tvPower(t.id, !on)
        }
    }

    // The receiver's power button.
    Component {
        id: receiverPower
        RoundButton {
            readonly property var r: remote.receiver
            size: 48
            enabled: r.connected
            lit: r.power
            accessibleName: r.power ? "Turn off" : "Turn on"
            iconPath: "M12 3v9M6.3 6.3a8 8 0 1 0 11.4 0"
            onClicked: App.hub.receiverPower(r.id, !r.power)
        }
    }

    // A TV: pairing, its apps, the touch surface, and the buttons.
    Component {
        id: tvRemote

        ColumnLayout {
            id: tv

            readonly property var t: remote.tv
            readonly property var watch: remote.watch
            readonly property bool paired: t.pairing === "paired"
            readonly property bool apple: t.kind === "appletv"
            readonly property bool live: t.connected

            // In a watch, the hub sends each button where it belongs: volume to the sound, the rest to the source.
            function key(name) {
                if (watch)
                    App.hub.watchKey(watch.id, name)
                else
                    App.hub.tvKey(t.id, name)
            }

            spacing: 18

            // Not paired yet: the TV has to allow the hub first.
            Rectangle {
                Layout.fillWidth: true
                visible: !tv.paired
                implicitHeight: pairColumn.implicitHeight + 28
                radius: Theme.radiusMd
                color: "transparent"
                border.color: Theme.lineStrong
                ColumnLayout {
                    id: pairColumn
                    x: 16
                    y: 14
                    width: parent.width - 32
                    spacing: 12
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
                    RowLayout {
                        spacing: 10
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
                            enabled: App.hub.connected && (tv.apple || tv.t.power === "on")
                            kind: "primary"
                            text: tv.t.pairing === "denied" ? "Try again" : "Pair"
                            onClicked: App.hub.tvPair(tv.t.id)
                        }
                    }
                }
            }

            // The TV's apps, of those the hub knows, showing the one on screen.
            LumenCombo {
                id: apps
                readonly property int showing: tv.t.apps.findIndex(a => a.id === tv.t.app)
                Layout.fillWidth: true
                visible: tv.paired && tv.t.apps.length > 0
                opacity: tv.live ? 1 : 0.45
                implicitHeight: 44
                font.pixelSize: Theme.sizeBody
                model: tv.t.apps
                textRole: "name"
                valueRole: "id"
                shown: showing
                displayText: currentIndex >= 0 ? currentText : "Open an app…"
                enabled: App.hub.connected && (tv.apple ? tv.live : tv.t.power === "on")
                Accessible.name: "Open an app on " + tv.t.name
                onActivated: index => {
                    App.hub.tvApp(tv.t.id, tv.t.apps[index].id)
                    // Back to what the TV reports, once it has switched.
                    currentIndex = shown
                }
            }

            // The touch surface: swipe to move, tap to select.
            Rectangle {
                id: pad

                // How far a finger goes for one step; further, more steps, as on the iPhone's remote.
                readonly property real step: Math.max(44, width / 6)

                function send(name, x, y) {
                    tv.key(name)
                    cue.show(name, x, y)
                }

                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(width * 0.9, view.narrow ? 300 : 340)
                visible: tv.paired
                enabled: tv.live
                opacity: enabled ? 1 : 0.45
                radius: 24
                color: Qt.darker(Theme.surface, 1.35)
                border.color: pad.activeFocus ? Theme.lineHover : Theme.line
                activeFocusOnTab: true
                Accessible.role: Accessible.Pane
                Accessible.name: "Touch surface: swipe to move, tap to select. Arrow keys and Return work too."

                Keys.onPressed: event => {
                    const keys = { [Qt.Key_Up]: "up", [Qt.Key_Down]: "down", [Qt.Key_Left]: "left",
                                   [Qt.Key_Right]: "right", [Qt.Key_Return]: "select", [Qt.Key_Enter]: "select",
                                   [Qt.Key_Space]: "select", [Qt.Key_Escape]: "back", [Qt.Key_Backspace]: "back" }
                    if (keys[event.key] !== undefined) {
                        pad.send(keys[event.key], pad.width / 2, pad.height / 2)
                        event.accepted = true
                    }
                }

                Text {
                    anchors.centerIn: parent
                    width: parent.width - 48
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: "Swipe to move · Tap to select"
                    color: Theme.alpha(Theme.muted, 0.55)
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }

                // Where the finger is, and which way the last step went.
                Item {
                    id: cue
                    anchors.fill: parent

                    function show(name, x, y) {
                        dot.x = x - dot.width / 2
                        dot.y = y - dot.height / 2
                        arrow.rotation = ({ up: 0, right: 90, down: 180, left: 270 })[name] || 0
                        arrow.visible = name !== "select"
                        flash.restart()
                    }

                    Rectangle {
                        id: dot
                        width: 64
                        height: 64
                        radius: 32
                        color: Theme.alpha(Theme.text, 0.10)
                        opacity: 0
                    }
                    Icon {
                        id: arrow
                        anchors.centerIn: parent
                        path: "M6 15l6-6 6 6"
                        size: 40
                        color: Theme.text
                        opacity: 0
                    }
                    ParallelAnimation {
                        id: flash
                        NumberAnimation { target: dot; property: "opacity"; from: 1; to: 0; duration: 380; easing.type: Easing.OutCubic }
                        NumberAnimation { target: arrow; property: "opacity"; from: 0.55; to: 0; duration: 380; easing.type: Easing.OutCubic }
                    }
                }

                MouseArea {
                    id: touch

                    property real fromX: 0
                    property real fromY: 0
                    property real startX: 0
                    property real startY: 0
                    property int steps: 0

                    anchors.fill: parent
                    // The page doesn't scroll under a swipe.
                    preventStealing: true
                    onPressed: mouse => {
                        pad.forceActiveFocus()
                        fromX = startX = mouse.x
                        fromY = startY = mouse.y
                        steps = 0
                    }
                    // Each step's length moved along one way is one press of that arrow.
                    onPositionChanged: mouse => {
                        const dx = mouse.x - fromX
                        const dy = mouse.y - fromY
                        if (Math.abs(dx) >= pad.step && Math.abs(dx) > Math.abs(dy)) {
                            pad.send(dx > 0 ? "right" : "left", mouse.x, mouse.y)
                            fromX += dx > 0 ? pad.step : -pad.step
                            fromY = mouse.y
                            steps += 1
                        } else if (Math.abs(dy) >= pad.step && Math.abs(dy) > Math.abs(dx)) {
                            pad.send(dy > 0 ? "down" : "up", mouse.x, mouse.y)
                            fromY += dy > 0 ? pad.step : -pad.step
                            fromX = mouse.x
                            steps += 1
                        }
                    }
                    // No step yet: a touch that hardly moved is a tap, a quick short flick one step.
                    onReleased: mouse => {
                        const dx = mouse.x - startX
                        const dy = mouse.y - startY
                        if (steps > 0)
                            return
                        if (Math.max(Math.abs(dx), Math.abs(dy)) < 14)
                            pad.send("select", mouse.x, mouse.y)
                        else if (Math.abs(dx) > Math.abs(dy))
                            pad.send(dx > 0 ? "right" : "left", mouse.x, mouse.y)
                        else
                            pad.send(dy > 0 ? "down" : "up", mouse.x, mouse.y)
                    }
                }

                // A trackpad's two-finger scroll, or a mouse wheel: a step per step's length.
                WheelHandler {
                    property real sumX: 0
                    property real sumY: 0
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    onWheel: event => {
                        const px = event.pixelDelta.x !== 0 || event.pixelDelta.y !== 0
                        sumX += px ? -event.pixelDelta.x : -event.angleDelta.x / 2
                        sumY += px ? -event.pixelDelta.y : -event.angleDelta.y / 2
                        if (Math.abs(sumX) >= pad.step && Math.abs(sumX) > Math.abs(sumY)) {
                            pad.send(sumX > 0 ? "right" : "left", pad.width / 2, pad.height / 2)
                            sumX = 0
                            sumY = 0
                        } else if (Math.abs(sumY) >= pad.step) {
                            pad.send(sumY > 0 ? "down" : "up", pad.width / 2, pad.height / 2)
                            sumX = 0
                            sumY = 0
                        }
                        event.accepted = true
                    }
                }
            }

            // The buttons, in the same place on every TV: Back, Home, Menu; playback; volume.
            Column {
                Layout.alignment: Qt.AlignHCenter
                visible: tv.paired
                spacing: 12
                opacity: tv.live ? 1 : 0.45

                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 22
                    RoundButton { size: 60; enabled: tv.live; accessibleName: "Back"; iconPath: "M15 6l-6 6 6 6"; onClicked: tv.key("back") }
                    RoundButton {
                        size: 60
                        enabled: tv.live
                        accessibleName: tv.apple ? "TV" : "Home"
                        // The Apple TV's TV button is a screen; the Samsung's Home, a house.
                        iconPath: tv.apple ? "M3 5h18v12H3zM8 21h8M12 17v4" : "M3 11l9-7 9 7M5 10v10h5v-6h4v6h5V10"
                        onClicked: tv.key("home")
                    }
                    RoundButton { size: 60; enabled: tv.live; accessibleName: "Menu"; iconPath: "M4 7h16M4 12h16M4 17h16"; onClicked: tv.key("menu") }
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 22
                    RoundButton { visible: !tv.apple; size: 60; enabled: tv.live; accessibleName: "Rewind"; iconPath: "M11 6l-7 6 7 6zM20 6l-7 6 7 6z"; onClicked: tv.key("rewind") }
                    RoundButton { visible: tv.apple; size: 60; enabled: tv.live; accessibleName: "Play or pause"; iconPath: "M4 5l9 7-9 7zM16 5v14M20 5v14"; onClicked: tv.key("playPause") }
                    RoundButton { visible: !tv.apple; size: 60; enabled: tv.live; accessibleName: "Play"; iconPath: "M7 5l12 7-12 7z"; onClicked: tv.key("play") }
                    RoundButton { visible: !tv.apple; size: 60; enabled: tv.live; accessibleName: "Pause"; iconPath: "M8 5v14M16 5v14"; onClicked: tv.key("pause") }
                    RoundButton { visible: !tv.apple; size: 60; enabled: tv.live; accessibleName: "Fast forward"; iconPath: "M13 6l7 6-7 6zM4 6l7 6-7 6z"; onClicked: tv.key("forward") }
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 22
                    RoundButton { size: 60; enabled: tv.live; accessibleName: "Volume down"; label: "−"; onClicked: tv.key("volumeDown") }
                    RoundButton { visible: !tv.apple || tv.watch !== null; size: 60; enabled: tv.live; accessibleName: "Mute"; iconPath: "M4 9v6h4l5 4V5L8 9H4zM17 9l4 6M21 9l-4 6"; onClicked: tv.key("mute") }
                    RoundButton { size: 60; enabled: tv.live; accessibleName: "Volume up"; label: "+"; onClicked: tv.key("volumeUp") }
                }
            }

            // The input (the Samsung), and forgetting the pairing.
            RowLayout {
                Layout.fillWidth: true
                visible: tv.paired
                spacing: 12
                Chip {
                    visible: !tv.apple
                    opacity: tv.live ? 1 : 0.45
                    enabled: tv.live
                    // The TV goes to HDMI, and on to the next HDMI pressed again.
                    text: "HDMI"
                    Accessible.name: "Input: HDMI"
                    onClicked: App.hub.tvInput(tv.t.id, "HDMI")
                }
                Item { Layout.fillWidth: true }
                LumenButton {
                    kind: "ghost"
                    enabled: App.hub.connected
                    text: "Forget pairing"
                    onClicked: App.hub.tvForget(tv.t.id)
                }
            }
        }
    }

    // The receiver: volume, mute, inputs and sound modes, all it had before, in the remote's place.
    Component {
        id: receiverRemote

        ColumnLayout {
            id: card

            readonly property var r: remote.receiver
            readonly property bool live: r.connected && r.power

            spacing: 22

            // Volume: the number, the slider, then down, mute and up as on a TV's remote.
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
                Row {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 6
                    spacing: 22
                    RoundButton { size: 60; enabled: card.live; label: "−"; accessibleName: "Volume down"; onClicked: App.hub.receiverStep(card.r.id, -1) }
                    RoundButton {
                        size: 60
                        enabled: card.live
                        warn: card.r.mute
                        accessibleName: card.r.mute ? "Unmute" : "Mute"
                        iconPath: card.r.mute ? "M4 9v6h4l5 4V5L8 9H4zM17 9l4 6M21 9l-4 6"
                                              : "M4 9v6h4l5 4V5L8 9H4zM16.5 8.5a5 5 0 0 1 0 7M19 6a8.5 8.5 0 0 1 0 12"
                        onClicked: App.hub.receiverMute(card.r.id, !card.r.mute)
                    }
                    RoundButton { size: 60; enabled: card.live; label: "+"; accessibleName: "Volume up"; onClicked: App.hub.receiverStep(card.r.id, 1) }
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

            // Sound modes: the ones a receiver takes as a choice; the reported mode can be more particular
            // ("DOLBY ATMOS"), shown above.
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
