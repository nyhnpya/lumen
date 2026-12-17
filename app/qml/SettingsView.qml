import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Every tunable value, generated from Config's field table, grouped and with its explanation.
// Changes save immediately and take effect at once.
Flickable {
    id: view

    property bool narrow: false
    // Wall panel: Workbench and Audit aren't on the bar; they open from here.
    property bool panel: false

    signal openSection(int index)

    contentWidth: width
    contentHeight: column.implicitHeight + topMargin + bottomMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    readonly property var fields: App.config.fields
    readonly property var groups: {
        const seen = []
        for (const f of fields)
            if (!seen.includes(f.group))
                seen.push(f.group)
        return seen
    }
    // Re-read values whenever any of them changes.
    readonly property int revision: App.config.revision
    function current(key) { return revision, App.config.value(key) }

    ColumnLayout {
        id: column
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 860)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 28

        RowLayout {
            Layout.fillWidth: true
            Column {
                Layout.fillWidth: true
                spacing: 4
                Text {
                    text: "SAVED ON THIS DEVICE · APPLIES IMMEDIATELY"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.letterSpacing: 1.4
                }
                Text {
                    text: "Settings"
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: view.narrow ? 32 : Theme.sizeH1
                    font.weight: Font.DemiBold
                    font.letterSpacing: -0.8
                }
                // Which build this is, so a new installer can be told from the last one.
                Text {
                    text: "Lumen " + Qt.application.version
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                    font.features: { "tnum": 1 }
                }
            }
            LumenButton {
                Layout.alignment: Qt.AlignBottom
                text: "Restore defaults"
                enabled: view.fields.some(f => view.current(f.key) !== f.defaultValue)
                onClicked: App.config.resetAll()
            }
        }

        // Wall panel: the engineering tools, one tap down from Engineering so they stay out of the way.
        ColumnLayout {
            Layout.fillWidth: true
            visible: view.panel
            spacing: 10

            Text {
                text: "Engineering"
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: Theme.sizeH2
                font.weight: Font.DemiBold
            }
            Panel {
                Layout.fillWidth: true
                ColumnLayout {
                    width: parent.width
                    spacing: 14
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 16
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: "Tools for looking into the lights and the network. They're kept off this panel's bar."
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                        }
                        LumenButton {
                            id: showTools
                            checkable: true
                            text: checked ? "Hide" : "Show"
                        }
                    }
                    RowLayout {
                        visible: showTools.checked
                        spacing: 10
                        LumenButton {
                            text: "Workbench"
                            onClicked: view.openSection(5)
                        }
                        LumenButton {
                            text: "Audit"
                            onClicked: view.openSection(6)
                        }
                    }
                }
            }
        }

        // Mac: in the Dock, or only in the menu bar.
        ColumnLayout {
            Layout.fillWidth: true
            visible: App.dock.supported
            spacing: 10

            Text {
                text: "Mac"
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: Theme.sizeH2
                font.weight: Font.DemiBold
            }
            Panel {
                Layout.fillWidth: true
                RowLayout {
                    width: parent.width
                    spacing: 16
                    Column {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: "Show in Dock"
                            color: Theme.text
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeBody
                            font.weight: Font.Medium
                        }
                        Text {
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: "Lumen is always in the menu bar. Turn this off to keep it out of the Dock and the app "
                                  + "switcher, and open this window from the menu bar instead."
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                        }
                    }
                    GlowSwitch {
                        checked: App.dock.shown
                        onClicked: App.dock.shown = !App.dock.shown
                        Accessible.name: "Show in Dock"
                    }
                }
            }
        }

        // Lumen Hub: the home hub on Nexus DDS. While it's there, Lumen goes through it.
        ColumnLayout {
            Layout.fillWidth: true
            visible: App.hub.available
            spacing: 10

            Text {
                text: "Lumen Hub"
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: Theme.sizeH2
                font.weight: Font.DemiBold
            }
            Panel {
                Layout.fillWidth: true
                ColumnLayout {
                    width: parent.width
                    spacing: 14

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 16
                        Column {
                            Layout.fillWidth: true
                            spacing: 4
                            Text {
                                text: "Use Lumen Hub"
                                color: Theme.text
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeBody
                                font.weight: Font.Medium
                            }
                            Text {
                                width: parent.width
                                wrapMode: Text.Wrap
                                text: "When the hub is on the network, Lumen shows your lights as the hub reports them "
                                      + "and sends it your changes, so the hub is the one driving the lights. When it "
                                      + "isn't, Lumen talks to the lights directly."
                                color: Theme.muted
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeSmall
                            }
                        }
                        GlowSwitch {
                            checked: App.hub.enabled
                            onClicked: App.hub.enabled = !App.hub.enabled
                            Accessible.name: "Use Lumen Hub"
                        }
                    }

                    // Where things stand, in a sentence.
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        visible: App.hub.enabled
                        text: App.hub.status === "connected"
                              ? (App.manager.viaHub ? "Connected. Lumen is going through the hub (" + App.hub.deviceCount + " lights)."
                                                    : "Connected. Waiting for the hub's lights…")
                              : App.hub.status === "error" ? "Can't join the hub's domain: " + App.hub.error
                              : "Looking for the hub on domain " + App.hub.domain + "… Lumen talks to the lights directly meanwhile."
                        color: App.hub.status === "connected" ? Theme.ok : App.hub.status === "error" ? Theme.crit : Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        visible: App.hub.enabled
                        columns: view.narrow ? 1 : 2
                        columnSpacing: 16
                        rowSpacing: 6

                        Text {
                            text: "Domain"
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                        }
                        Text {
                            text: "Hub address"
                            visible: !view.narrow
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                        }
                        NumberField {
                            value: App.hub.domain
                            from: 0
                            to: 232
                            onEdited: v => App.hub.domain = v
                            Accessible.name: "Lumen Hub domain"
                        }
                        Text {
                            text: "Hub address"
                            visible: view.narrow
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                        }
                        LumenField {
                            Layout.fillWidth: true
                            text: App.hub.address
                            placeholderText: "e.g. 192.168.1.111"
                            onEditingFinished: App.hub.address = text
                            Accessible.name: "Lumen Hub address"
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: App.hub.enabled
                        wrapMode: Text.Wrap
                        text: "Lumen finds a wired hub by itself. If the hub is on Wi-Fi, give its address here."
                        color: Theme.faint
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeMeta
                    }
                }
            }
        }

        // LIFX Cloud: one token, kept in the Keychain; Lumen signs in by itself after that.
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 10

            Text {
                text: "LIFX Cloud"
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: Theme.sizeH2
                font.weight: Font.DemiBold
            }
            Panel {
                Layout.fillWidth: true
                ColumnLayout {
                    width: parent.width
                    spacing: 14

                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: App.cloud.hasToken
                              ? "Signed in. Lumen reads your LIFX app scenes and which lights your account knows, "
                                + "and signs in by itself every time it starts."
                              : "Connect your LIFX account to see the scenes you made in the LIFX app. LIFX only lets apps "
                                + "in with a personal access token: open cloud.lifx.com, log in, generate a token "
                                + "named Lumen, copy it, and paste it here. It's kept in your Keychain."
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }

                    // Not signed in: get and paste a token.
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: !App.cloud.hasToken
                        spacing: 10
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            LumenField {
                                id: token
                                Layout.fillWidth: true
                                echoMode: TextInput.Password
                                placeholderText: "Personal access token"
                                onAccepted: connectCloud.clicked()
                                Accessible.name: "LIFX Cloud token"
                            }
                            LumenButton {
                                kind: "ghost"
                                text: "Paste from clipboard"
                                onClicked: { token.selectAll(); token.paste() }
                            }
                        }
                        RowLayout {
                            spacing: 8
                            LumenButton {
                                text: "Open cloud.lifx.com"
                                onClicked: Qt.openUrlExternally("https://cloud.lifx.com/settings")
                            }
                            LumenButton {
                                id: connectCloud
                                kind: "primary"
                                text: App.cloud.busy ? "Checking…" : "Connect"
                                enabled: !App.cloud.busy && token.text.trim().length > 0
                                onClicked: App.cloud.setToken(token.text)
                            }
                        }
                    }

                    // Signed in: status, sync, sign out.
                    RowLayout {
                        Layout.fillWidth: true
                        visible: App.cloud.hasToken
                        spacing: 8
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: isNaN(App.cloud.lastSync) || !App.cloud.lastSync
                                  ? (App.cloud.busy ? "Reading your account…" : "Not read yet.")
                                  : App.cloud.lightCount + " lights and " + App.cloud.sceneCount + " scenes in your account · read "
                                    + Qt.formatTime(App.cloud.lastSync, "h:mm ap")
                            color: Theme.text
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                        }
                        LumenButton {
                            text: App.cloud.busy ? "Reading…" : "Sync now"
                            enabled: !App.cloud.busy
                            onClicked: App.cloud.refresh()
                        }
                        LumenButton { kind: "ghost"; text: "Sign out"; onClicked: { token.text = ""; App.cloud.signOut() } }
                    }

                    Text {
                        visible: !!App.cloud.error
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: App.cloud.error
                        color: Theme.crit
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                }
            }
        }

        // AT&T gateway: which network each light is on.
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 10

            Text {
                text: "AT&T gateway"
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: Theme.sizeH2
                font.weight: Font.DemiBold
            }
            Panel {
                Layout.fillWidth: true
                ColumnLayout {
                    width: parent.width
                    spacing: 14
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: "Lumen reads the gateway's Device List page to show which network each light is on. The "
                              + "gateway can't see past its own Ethernet ports, so name each port after what's plugged "
                              + "into it, e.g. your Deco's network."
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            Layout.preferredWidth: 120
                            text: "Address"
                            color: Theme.text
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeBody
                            font.weight: Font.DemiBold
                        }
                        LumenField {
                            Layout.fillWidth: true
                            text: App.gateway.address
                            placeholderText: "192.168.1.254"
                            onEditingFinished: App.gateway.address = text
                            Accessible.name: "Gateway address"
                        }
                        LumenButton {
                            text: App.gateway.reading ? "Reading…" : "Read now"
                            enabled: !App.gateway.reading && App.gateway.address !== ""
                            onClicked: App.gateway.refresh()
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: App.gateway.error
                              || (isNaN(App.gateway.lastRead) || !App.gateway.lastRead ? "Not read yet."
                                  : "Last read " + Qt.formatTime(App.gateway.lastRead, "h:mm:ss ap") + ".")
                        color: App.gateway.error ? Theme.crit : Theme.faint
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                    Repeater {
                        model: App.gateway.ports
                        delegate: RowLayout {
                            required property string modelData
                            Layout.fillWidth: true
                            spacing: 10
                            Text {
                                Layout.preferredWidth: 120
                                text: "Port " + modelData
                                color: Theme.text
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeBody
                                font.weight: Font.DemiBold
                            }
                            LumenField {
                                Layout.fillWidth: true
                                text: (App.gateway.revision, App.gateway.portName(modelData))
                                placeholderText: "What's plugged in here, e.g. LivingRoom (Deco)"
                                onEditingFinished: App.gateway.setPortName(modelData, text)
                                Accessible.name: "Name for port " + modelData
                            }
                        }
                    }
                }
            }
        }

        Repeater {
            model: view.groups
            delegate: ColumnLayout {
                id: group
                required property string modelData
                Layout.fillWidth: true
                spacing: 10

                Text {
                    text: group.modelData
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: Theme.sizeH2
                    font.weight: Font.DemiBold
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: rows.implicitHeight
                    radius: Theme.radiusLg
                    color: Theme.alpha(Theme.surface, 0.92)
                    border.color: Theme.line

                    Column {
                        id: rows
                        width: parent.width

                        Repeater {
                            model: view.fields.filter(f => f.group === group.modelData)
                            delegate: Item {
                                id: row
                                required property var modelData
                                required property int index
                                readonly property int value: view.current(modelData.key)
                                readonly property bool changed: value !== modelData.defaultValue
                                width: rows.width
                                height: layout.implicitHeight + 32

                                Rectangle {
                                    visible: row.index > 0
                                    width: parent.width - 36
                                    x: 18
                                    height: 1
                                    color: Theme.line
                                }

                                GridLayout {
                                    id: layout
                                    x: 18
                                    y: 16
                                    width: parent.width - 36
                                    columns: view.narrow ? 1 : 2
                                    columnSpacing: 24
                                    rowSpacing: 10

                                    Column {
                                        Layout.fillWidth: true
                                        spacing: 3
                                        Text {
                                            width: parent.width
                                            text: row.modelData.label
                                            color: Theme.text
                                            font.family: Theme.fontBody
                                            font.pixelSize: Theme.sizeBody
                                            font.weight: Font.DemiBold
                                        }
                                        Text {
                                            width: parent.width
                                            wrapMode: Text.Wrap
                                            text: row.modelData.help
                                            color: Theme.muted
                                            font.family: Theme.fontBody
                                            font.pixelSize: Theme.sizeSmall
                                        }
                                        Text {
                                            width: parent.width
                                            text: "Default " + row.modelData.defaultValue + " " + row.modelData.unit
                                                  + " · range " + row.modelData.min + "–" + row.modelData.max
                                            color: Theme.faint
                                            font.family: Theme.fontMono
                                            font.pixelSize: 11
                                        }
                                    }

                                    RowLayout {
                                        Layout.alignment: Qt.AlignTop | (view.narrow ? Qt.AlignLeft : Qt.AlignRight)
                                        spacing: 10
                                        NumberField {
                                            value: row.value
                                            from: row.modelData.min
                                            to: row.modelData.max
                                            step: row.modelData.step
                                            onEdited: v => App.config.setValue(row.modelData.key, v)
                                            Accessible.name: row.modelData.label
                                        }
                                        Text {
                                            Layout.preferredWidth: 88
                                            text: row.modelData.unit
                                            color: Theme.muted
                                            font.family: Theme.fontBody
                                            font.pixelSize: Theme.sizeSmall
                                            elide: Text.ElideRight
                                        }
                                        LumenButton {
                                            kind: "ghost"
                                            text: "Reset"
                                            opacity: row.changed ? 1 : 0
                                            enabled: row.changed
                                            onClicked: App.config.reset(row.modelData.key)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
