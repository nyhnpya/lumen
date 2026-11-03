import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Workbench: every device on the LAN, one inspected in detail, and the live packet log.
Flickable {
    id: view

    property bool narrow: false
    property var selected: null

    // Called from Home's "Open in Workbench".
    function show(device) { selected = device }

    contentWidth: width
    contentHeight: column.implicitHeight + topMargin + bottomMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    // Inspect something as soon as there is something.
    Connections {
        target: App.devices
        function onCountChanged() { if (!view.selected) view.selectFirst() }
    }
    function selectFirst() {
        if (App.devices.count > 0)
            selected = App.devices.data(App.devices.index(0, 0), Qt.UserRole + 1)
    }
    Component.onCompleted: selectFirst()

    ColumnLayout {
        id: column
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 1240)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 28

        RowLayout {
            Layout.fillWidth: true
            Column {
                Layout.fillWidth: true
                spacing: 4
                Text {
                    width: parent.width
                    elide: Text.ElideRight
                    text: ("LAN · " + App.devices.count + (App.devices.count === 1 ? " device" : " devices") + " answered GetService"
                           + (App.rooms.notRespondingCount ? " · " + App.rooms.notRespondingCount + " not responding" : "")
                           + (App.rooms.rememberedCount ? " · " + App.rooms.rememberedCount + " without power" : "")).toUpperCase()
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.letterSpacing: 1.4
                }
                Text {
                    text: "Workbench"
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: view.narrow ? 32 : Theme.sizeH1
                    font.weight: Font.DemiBold
                    font.letterSpacing: -0.8
                }
            }
            LumenButton {
                Layout.alignment: Qt.AlignBottom
                text: "Sweep subnet"
                onClicked: { sweepRow.visible = !sweepRow.visible; if (sweepRow.visible) range.forceActiveFocus() }
            }
            LumenButton {
                Layout.alignment: Qt.AlignBottom
                text: "Rescan network"
                onClicked: App.manager.rescan()
            }
        }

        // Sweep: GetService to every address, for lights broadcasts don't reach.
        Panel {
            id: sweepRow
            visible: false
            Layout.fillWidth: true
            property int countAtStart: 0

            ColumnLayout {
                width: parent.width
                spacing: 10
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: "Asks every address in a range directly, for lights that don't answer broadcasts: another subnet "
                          + "or VLAN, or a router that filters broadcast. It can't reach lights on Wi-Fi with client isolation."
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    LumenField {
                        id: range
                        Layout.fillWidth: true
                        placeholderText: App.discovery.localSubnets() || "192.168.1.0/24"
                        enabled: !App.discovery.sweeping
                        onAccepted: start.clicked()
                        Accessible.name: "Range to sweep"
                    }
                    LumenButton {
                        id: start
                        kind: App.discovery.sweeping ? "normal" : "primary"
                        text: App.discovery.sweeping ? "Stop" : "Sweep"
                        onClicked: {
                            if (App.discovery.sweeping) {
                                App.discovery.stopSweep()
                            } else {
                                sweepRow.countAtStart = App.devices.count
                                App.discovery.sweep(range.text)
                            }
                        }
                    }
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    visible: text.length > 0
                    text: App.discovery.sweepError
                          || (App.discovery.sweepTotal === 0 ? ""
                              : (App.discovery.sweeping ? "Asked " : "Done: asked ") + App.discovery.sweepDone + " of "
                                + App.discovery.sweepTotal + " addresses · "
                                + (App.devices.count - sweepRow.countAtStart) + " new light"
                                + (App.devices.count - sweepRow.countAtStart === 1 ? "" : "s") + " found")
                    color: App.discovery.sweepError ? Theme.crit : Theme.muted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.sizeMeta
                }
            }
        }

        SetupNetworks { Layout.fillWidth: true }

        // Table on the left, inspector and log on the right; stacked below 960 px.
        GridLayout {
            Layout.fillWidth: true
            columns: column.width >= 960 ? 2 : 1
            columnSpacing: 20
            rowSpacing: 20

            DeviceTable {
                Layout.fillWidth: true
                Layout.preferredWidth: 135
                Layout.alignment: Qt.AlignTop
                selected: view.selected
                onPicked: d => view.selected = d
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 100
                Layout.alignment: Qt.AlignTop
                spacing: 20

                Loader {
                    Layout.fillWidth: true
                    active: !!view.selected
                    sourceComponent: Inspector { device: view.selected }
                }
                PacketLogPanel {
                    Layout.fillWidth: true
                    device: view.selected
                }
            }
        }
    }
}
