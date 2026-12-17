import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Scenes: make one from how the lights look now, and bring it back with a fade. Lumen's own scenes are
// kept on Lumen Hub; the LIFX app's show alongside, read-only.
Flickable {
    id: view

    property bool narrow: false
    property bool capturing: false
    property bool cloudHint: false
    // Last apply result per scene id: { done, failed: [labels] }.
    property var results: ({})

    contentWidth: width
    contentHeight: column.implicitHeight + topMargin + bottomMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    function startNew() {
        capturing = true
        sceneName.forceActiveFocus()
        contentY = -topMargin
    }

    Connections {
        target: App.scenes
        function onApplied(id, done, failed) {
            const r = Object.assign({}, view.results)
            r[id] = { done: done, failed: App.scenes.applyFailed }
            view.results = r
        }
    }

    ColumnLayout {
        id: column
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 1240)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 28

        GridLayout {
            Layout.fillWidth: true
            columns: view.narrow ? 1 : 2
            rowSpacing: 16
            Column {
                Layout.fillWidth: true
                spacing: 4
                Text {
                    text: (App.scenes.count + (App.scenes.count === 1 ? " scene" : " scenes") + " · kept on Lumen Hub").toUpperCase()
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.letterSpacing: 1.4
                }
                Text {
                    text: "Scenes"
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: view.narrow ? 32 : Theme.sizeH1
                    font.weight: Font.DemiBold
                    font.letterSpacing: -0.8
                }
            }
            Row {
                Layout.alignment: Qt.AlignBottom | (view.narrow ? Qt.AlignLeft : Qt.AlignRight)
                spacing: 8
                LumenButton {
                    text: App.cloud.busy ? "Syncing…" : "Sync with LIFX Cloud"
                    enabled: !App.cloud.busy
                    onClicked: App.cloud.hasToken ? App.cloud.refresh() : view.cloudHint = true
                }
                LumenButton {
                    kind: "primary"
                    text: "+  New scene"
                    enabled: !view.capturing && App.devices.count > 0
                    onClicked: view.startNew()
                }
            }
        }

        // Lumen's scenes live on the hub: without it, only the cloud's show.
        Panel {
            Layout.fillWidth: true
            visible: !App.scenes.canSave
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: !App.hub.enabled
                      ? "Lumen's scenes live on Lumen Hub. Turn on Settings › Lumen Hub to see, apply and capture them."
                      : App.hub.connected
                      ? "This Lumen Hub is too old to keep scenes. Update it, and Lumen's scenes will show here."
                      : "Lumen's scenes live on Lumen Hub. They'll show here as soon as Lumen can reach the hub."
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeBody
            }
        }

        Text {
            Layout.fillWidth: true
            visible: (view.cloudHint && !App.cloud.hasToken) || !!App.cloud.error
            wrapMode: Text.Wrap
            text: App.cloud.error || "To see your LIFX app scenes here, connect your LIFX account in Settings › LIFX Cloud."
            color: App.cloud.error ? Theme.crit : Theme.warn
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }

        // Capture: name, rooms, fade.
        Panel {
            Layout.fillWidth: true
            visible: view.capturing
            ColumnLayout {
                width: parent.width
                spacing: 14
                Text {
                    text: "NEW SCENE"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.weight: Font.Medium
                    font.letterSpacing: 1.4
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: "Set the lights the way you want them (on Home, or with the wall switches), then save. "
                          + "The scene remembers each light in the rooms you pick: on or off, colour and brightness."
                    color: Theme.text
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeBody
                }
                LumenField {
                    id: sceneName
                    Layout.fillWidth: true
                    placeholderText: "Name, e.g. Evening"
                    onAccepted: captureButton.clicked()
                }
                Column {
                    Layout.fillWidth: true
                    spacing: 8
                    Text {
                        text: "Rooms"
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                    Flow {
                        id: roomChips
                        width: parent.width
                        spacing: 8
                        property var picked: []   // group ids; empty means every room
                        Chip {
                            text: "Every room"
                            selected: roomChips.picked.length === 0
                            onClicked: roomChips.picked = []
                        }
                        Repeater {
                            model: App.rooms
                            delegate: Chip {
                                required property var room
                                text: room.name
                                selected: roomChips.picked.includes(room.groupId)
                                onClicked: roomChips.picked = selected ? roomChips.picked.filter(g => g !== room.groupId)
                                                                     : roomChips.picked.concat([room.groupId])
                            }
                        }
                    }
                }
                RowLayout {
                    spacing: 10
                    Text {
                        text: "Fade"
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                    NumberField { id: fade; value: 500; from: 0; to: 60000; step: 250 }
                    Text {
                        text: "ms"
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                }
                RowLayout {
                    spacing: 8
                    LumenButton {
                        id: captureButton
                        kind: "primary"
                        text: "Save scene"
                        enabled: App.scenes.canSave
                        onClicked: {
                            App.scenes.capture(sceneName.text, roomChips.picked, fade.value)
                            sceneName.text = ""
                            roomChips.picked = []
                            view.capturing = false
                        }
                    }
                    LumenButton { kind: "ghost"; text: "Cancel"; onClicked: view.capturing = false }
                }
            }
        }

        Text {
            visible: App.scenes.count === 0 && !view.capturing && App.scenes.canSave
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "No scenes of your own yet. Set the lights the way you like them, then press New scene."
            color: Theme.faint
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeBody
        }

        // Cards: as many 260px+ columns as fit.
        Item {
            Layout.fillWidth: true
            implicitHeight: cards.height
            Flow {
                id: cards
                width: parent.width
                readonly property int gap: 16
                readonly property int columns: view.narrow ? 1 : Math.max(1, Math.floor((width + gap) / (260 + gap)))
                readonly property real cellWidth: (width - (columns - 1) * gap) / columns
                spacing: gap

                Repeater {
                    model: App.scenes
                    delegate: SceneCard {
                        width: cards.cellWidth
                        result: view.results[sceneId]
                        onEditRequested: (id, name, fade) => sceneEditor.openScene(id, name, fade)
                    }
                }

                // Always one more card: make a new scene.
                Rectangle {
                    visible: !view.capturing && App.devices.count > 0
                    width: cards.cellWidth
                    height: 180
                    radius: Theme.radiusLg
                    color: newArea.containsMouse ? Theme.raised : "transparent"
                    border.color: newArea.containsMouse ? Theme.lineHover : Theme.lineStrong
                    Column {
                        anchors.centerIn: parent
                        spacing: 6
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "+"
                            color: Theme.accent
                            font.family: Theme.fontDisplay
                            font.pixelSize: 40
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "New scene"
                            color: Theme.text
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeBody
                            font.weight: Font.Medium
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "from the lights as they are now"
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                        }
                    }
                    MouseArea {
                        id: newArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: view.startNew()
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Scenes you make here are kept on Lumen Hub, so every Mac and the hub's web page share them. "
                  + "Scenes marked “In LIFX Cloud” come from your LIFX app and are changed there. Scenes are applied "
                  + "over your network with Reliable delivery: colour first, then each light fades on."
            color: Theme.faint
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeMeta
        }
    }

    SceneEditor {
        id: sceneEditor
        narrow: view.narrow
    }
}
