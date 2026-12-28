import QtQuick
import QtQuick.Layouts
import LumenApp

// One scene: its colours pooled across the top, what it covers, Apply with live progress, and
// update / rename / fade / delete.
Rectangle {
    id: card

    required property string sceneId
    required property string name
    required property int fadeMs
    required property int lightCount
    required property int onCount
    required property var colors
    required property string rooms
    required property bool cloud            // from LIFX Cloud: read-only here except the fade

    signal editRequested(string sceneId, string name, int fadeMs)
    property var result: undefined          // { done, failed } from the last apply

    readonly property bool applying: App.scenes.applying === sceneId
    // On: Lumen Hub holds its lights, to put them back as they were when it's turned off.
    readonly property bool on: (App.hub.holds || []).some(h => h.kind === "scene" && h.sourceId === sceneId)
    property string mode: ""                // "", "more", "rename", "delete"

    implicitHeight: body.implicitHeight + glow.height
    radius: Theme.radiusLg
    color: Theme.surface
    border.color: applying || on ? Theme.accent : Theme.line
    clip: true

    // Up to five of the scene's lit colours, pooled across the top.
    Item {
        id: glow
        width: parent.width
        height: 120
        Repeater {
            model: card.colors.slice(0, 5)
            delegate: Glow {
                required property string modelData
                required property int index
                readonly property int n: Math.min(card.colors.length, 5)
                width: 150
                height: 150
                x: (index + 0.5) * card.width / n - width / 2
                y: index % 2 ? -10 : -40
                color: modelData
                strength: 0.8
            }
        }
        Text {
            anchors.centerIn: parent
            visible: card.colors.length === 0
            text: "All off"
            color: Theme.faint
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }
    }

    ColumnLayout {
        id: body
        anchors.top: glow.bottom
        width: parent.width
        spacing: 10

        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            Layout.topMargin: 0
            spacing: 10

            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: card.name
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: Theme.sizeH2
                font.weight: Font.DemiBold
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: card.lightCount + (card.lightCount === 1 ? " light" : " lights")
                      + (card.onCount < card.lightCount ? " (" + card.onCount + " on)" : "")
                      + (card.rooms ? " · " + card.rooms : "") + " · " + (card.fadeMs / 1000).toFixed(1) + " s fade"
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
            }

            // Progress, or how the last apply went.
            Text {
                Layout.fillWidth: true
                visible: text !== ""
                wrapMode: Text.Wrap
                text: card.applying ? "Applying… " + App.scenes.applyDone + " of " + App.scenes.applyTotal
                    : !card.result ? ""
                    : card.result.failed.length === 0 ? "Applied to all " + card.result.done + " lights"
                    : card.result.failed.length + " didn't respond: " + card.result.failed.join(", ")
                color: card.applying ? Theme.accent : card.result && card.result.failed.length ? Theme.warn : Theme.ok
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
            }

            RowLayout {
                Layout.fillWidth: true
                visible: card.mode === "" || card.mode === "more"
                Pill { text: card.cloud ? "In LIFX Cloud" : "On Lumen Hub"; tone: card.cloud ? Theme.ok : Theme.info }
                Item { Layout.fillWidth: true }
                LumenButton {
                    kind: "ghost"
                    text: "⋯"
                    implicitWidth: 40
                    leftPadding: 0
                    rightPadding: 0
                    onClicked: card.mode = card.mode === "more" ? "" : "more"
                    Accessible.name: "More for " + card.name
                }
                LumenButton {
                    visible: !card.cloud
                    text: "Edit"
                    enabled: App.scenes.canSave
                    onClicked: card.editRequested(card.sceneId, card.name, card.fadeMs)
                    Accessible.name: "Edit " + card.name
                }
                LumenButton {
                    visible: card.on && !card.applying
                    text: "Turn off"
                    onClicked: App.hub.sceneOff(card.sceneId)
                    Accessible.name: "Turn off " + card.name + ", the lights back as they were"
                }
                LumenButton {
                    kind: "primary"
                    text: card.applying ? "Applying…" : card.on ? "Apply again" : "Apply"
                    enabled: App.scenes.applying === ""
                    onClicked: App.scenes.apply(card.sceneId)
                }
            }

            Flow {
                Layout.fillWidth: true
                visible: card.mode === "more"
                spacing: 8
                LumenButton {
                    visible: !card.cloud
                    text: "Update from lights now"
                    onClicked: { App.scenes.update(card.sceneId); card.mode = "" }
                }
                LumenButton {
                    visible: !card.cloud
                    text: "Rename"
                    onClicked: { card.mode = "rename"; renameField.text = card.name; renameField.forceActiveFocus() }
                }
                Text {
                    visible: card.cloud
                    width: card.width - 32   // the card, not the Flow: that would size itself from this text
                    wrapMode: Text.Wrap
                    text: "Change this scene in the LIFX app; Lumen Home picks up the change at the next sync. The fade is Lumen Home's own."
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }
                RowLayout {
                    spacing: 6
                    NumberField {
                        value: card.fadeMs
                        from: 0
                        to: 60000
                        step: 250
                        onEdited: v => App.scenes.setFade(card.sceneId, v)
                        Accessible.name: "Fade in milliseconds"
                    }
                    Text {
                        text: "ms fade"
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                }
                LumenButton { visible: !card.cloud; kind: "danger"; text: "Delete"; onClicked: card.mode = "delete" }
            }

            RowLayout {
                Layout.fillWidth: true
                visible: card.mode === "rename"
                spacing: 8
                LumenField {
                    id: renameField
                    Layout.fillWidth: true
                    onAccepted: renameSave.clicked()
                    Keys.onEscapePressed: card.mode = ""
                }
                LumenButton {
                    id: renameSave
                    kind: "primary"
                    text: "Save"
                    enabled: renameField.text.trim().length > 0
                    onClicked: { App.scenes.rename(card.sceneId, renameField.text); card.mode = "" }
                }
                LumenButton { kind: "ghost"; text: "Cancel"; onClicked: card.mode = "" }
            }

            Flow {
                Layout.fillWidth: true
                visible: card.mode === "delete"
                spacing: 8
                Text {
                    height: 34
                    verticalAlignment: Text.AlignVCenter
                    text: "Delete “" + card.name + "”?"
                    color: Theme.warn
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }
                LumenButton { kind: "danger"; text: "Delete"; onClicked: App.scenes.remove(card.sceneId) }
                LumenButton { kind: "ghost"; text: "Cancel"; onClicked: card.mode = "" }
            }
        }
    }
}
