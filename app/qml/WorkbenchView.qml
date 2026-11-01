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
                           + (App.rooms.offlineCount ? " · " + App.rooms.offlineCount + " not responding" : "")).toUpperCase()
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
                text: "Rescan network"
                onClicked: App.manager.rescan()
            }
        }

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
