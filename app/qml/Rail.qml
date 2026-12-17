import QtQuick
import QtQuick.Controls
import LumenApp

// Section navigation: a vertical icon rail on wide screens, a bottom bar on narrow ones.
Rectangle {
    id: rail

    property int current: 0
    property bool narrow: false
    // Wall panel: the engineering tools (Workbench, Audit) leave the bar; Settings opens them.
    property bool tucked: false
    readonly property var sections: [
        { name: "Home", icon: "M3 11l9-7 9 7v9a1 1 0 0 1-1 1h-5v-6H9v6H4a1 1 0 0 1-1-1z" },
        { name: "Scenes", icon: "M12 9a4 4 0 1 0-8 0a4 4 0 1 0 8 0M20 9a4 4 0 1 0-8 0a4 4 0 1 0 8 0M16 15a4 4 0 1 0-8 0a4 4 0 1 0 8 0" },
        { name: "Automations", icon: "M12 7v5l3 2M21 12a9 9 0 1 1-18 0a9 9 0 0 1 18 0" },
        { name: "Climate", icon: "M10 14.5V5a2 2 0 1 1 4 0v9.5a4 4 0 1 1-4 0zM12 17.5v-6" },
        { name: "Remote", icon: "M8 3h8a1 1 0 0 1 1 1v16a1 1 0 0 1-1 1H8a1 1 0 0 1-1-1V4a1 1 0 0 1 1-1zM12 7.5v.01M10 12h4M12 10v4M10 17h.01M14 17h.01" },
        { name: "Workbench", tool: true, icon: "M4 17l5-5-5-5M12 19h8" },
        { name: "Audit", tool: true, icon: "M12 3l8 4v5c0 5-3.5 8-8 9-4.5-1-8-4-8-9V7zM9 12l2 2 4-4" },
        { name: "Settings", icon: "M4 7h9M17 7h3M15 5v4M4 12h3M11 12h9M9 10v4M4 17h11M19 17h1M17 15v4" },
    ]
    // The sections on the bar, each with its place in `sections` (the view it opens).
    readonly property var shown: sections.map((s, i) => Object.assign({ index: i }, s))
                                         .filter(s => !(tucked && s.tool))

    // The bottom bar sits over scrolling content: solid enough that text doesn't show through.
    color: narrow ? Theme.ink : Theme.alpha(Theme.ink, 0.7)
    implicitWidth: 84
    implicitHeight: 64

    Rectangle {
        // Divider towards the content.
        color: Theme.line
        width: rail.narrow ? parent.width : 1
        height: rail.narrow ? 1 : parent.height
        anchors.right: rail.narrow ? undefined : parent.right
        anchors.top: parent.top
    }

    // Brand: a small lit bulb.
    Orb {
        visible: !rail.narrow
        anchors.horizontalCenter: parent.horizontalCenter
        y: 29
        width: 22
        height: 22
        color: Theme.accent
        brightness: 0.6
    }

    Grid {
        id: items
        anchors.horizontalCenter: parent.horizontalCenter
        y: rail.narrow ? 6 : 78
        columns: rail.narrow ? rail.shown.length : 1
        // Narrow: as many as there are sections across the bar, each as wide as fits.
        readonly property real itemWidth: rail.narrow ? Math.min(62, (rail.width - 8) / rail.shown.length) : 62
        spacing: rail.narrow ? Math.max(0, (rail.width - 8 - itemWidth * rail.shown.length) / (rail.shown.length - 1)) : 6

        Repeater {
            model: rail.shown
            delegate: AbstractButton {
                id: item
                required property var modelData
                // A tucked-away tool counts as Settings, where it was opened from.
                readonly property bool active: rail.current === modelData.index
                                               || (modelData.name === "Settings" && rail.tucked
                                                   && rail.sections[rail.current].tool === true)
                width: items.itemWidth
                height: 54
                focusPolicy: Qt.StrongFocus
                Accessible.name: modelData.name
                ToolTip.visible: rail.narrow && items.itemWidth < 56 && hovered
                ToolTip.text: modelData.name
                ToolTip.delay: 500
                onClicked: rail.current = modelData.index

                background: Rectangle {
                    radius: Theme.radiusMd
                    color: item.active ? Theme.accentWash : item.hovered ? Theme.line : "transparent"
                    FocusRing { target: item; radius: Theme.radiusMd }
                }
                contentItem: Column {
                    spacing: 4
                    topPadding: rail.narrow && items.itemWidth < 56 ? 15 : 8
                    Icon {
                        anchors.horizontalCenter: parent.horizontalCenter
                        path: item.modelData.icon
                        color: item.active ? Theme.accent : item.hovered ? Theme.text : Theme.muted
                    }
                    Text {
                        // Too tight for words (a narrow bar of many sections): icons only.
                        visible: !rail.narrow || items.itemWidth >= 56
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: item.modelData.name
                        color: item.active ? Theme.accent : item.hovered ? Theme.text : Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: rail.narrow && items.itemWidth < 62 ? 10 : 11
                        font.letterSpacing: rail.narrow && items.itemWidth < 62 ? 0 : 0.4
                    }
                }
            }
        }
    }

    // How Lumen reaches the lights: HUB through Lumen Hub over DDS, LAN directly. Green once
    // anything has answered.
    Column {
        visible: !rail.narrow
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20
        Row {
            id: link
            spacing: 4
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 6; height: 6; radius: 3
                color: App.rooms.deviceCount > App.rooms.offlineCount ? Theme.ok : Theme.faint
            }
            Text {
                text: App.manager.viaHub ? "HUB" : "LAN"
                color: App.manager.viaHub ? Theme.accent : Theme.muted
                font.family: Theme.fontMono
                font.pixelSize: 10
            }
            HoverHandler { id: linkHover }
            ToolTip.visible: linkHover.hovered
            ToolTip.delay: 400
            ToolTip.text: App.manager.viaHub ? "Through Lumen Hub over DDS (domain " + App.hub.domain + ")"
                                             : "Directly to the lights on the local network"
            Accessible.name: ToolTip.text
        }
    }
}
