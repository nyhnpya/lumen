import QtQuick
import QtQuick.Controls
import LumenApp

// Step 2 shell: a live list of every device on the LAN. The full Home, Scenes, Workbench and
// Audit views from design/mockup.html replace this in step 3.
ApplicationWindow {
    id: window

    required property var manager
    required property var devices

    width: 1100
    height: 780
    minimumWidth: 420
    minimumHeight: 480
    visible: true
    title: "Lumen"
    color: Theme.ink

    ListView {
        id: list

        anchors.fill: parent
        anchors.leftMargin: Math.max(16, (width - 900) / 2)
        anchors.rightMargin: anchors.leftMargin
        topMargin: 32
        bottomMargin: 32
        spacing: 8
        clip: true
        model: window.devices

        header: Item {
            width: list.width
            height: 96

            Column {
                anchors.left: parent.left
                spacing: 4

                Text {
                    text: "Lights"
                    color: Theme.text
                    font.pixelSize: 36
                    font.weight: Font.DemiBold
                }
                Text {
                    text: window.devices.count === 0
                          ? "Looking for lights on your network…"
                          : window.devices.count + (window.devices.count === 1 ? " device" : " devices") + " found"
                    color: Theme.muted
                    font.pixelSize: 14
                }
            }
        }

        section.property: "group"
        section.delegate: Item {
            required property string section
            width: list.width
            height: 44

            Text {
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 6
                text: parent.section
                color: Theme.text
                font.pixelSize: 19
                font.weight: Font.DemiBold
            }
        }

        delegate: DeviceRow {
            width: list.width
            onPowerToggled: on => window.manager.setPower(device.serial, on)
        }

        // No current item: otherwise the view chases row 0 as discovery inserts rows above it.
        currentIndex: -1

        // Rows inserted or re-sorted above the viewport push it down. Stay at the top while
        // discovery settles, until the user scrolls somewhere themselves.
        property bool pinnedToTop: true
        onMovementStarted: pinnedToTop = false
        onMovementEnded: pinnedToTop = atYBeginning
        function keepPinned() { if (pinnedToTop) Qt.callLater(scrollToTop) }
        // originY already includes the header; overshooting it starts a rebound that counts as a
        // "movement" and would unpin the view.
        function scrollToTop() { contentY = originY - topMargin }
        Connections {
            target: window.devices
            function onRowsInserted() { list.keepPinned() }
            function onRowsMoved() { list.keepPinned() }
        }

        // Only animate displacement. An add fade gets interrupted by the re-sorts that follow
        // discovery, and leaves rows stuck invisible.
        displaced: Transition {
            NumberAnimation { properties: "y"; duration: 250; easing.type: Easing.OutCubic }
        }
    }
}
