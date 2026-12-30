import QtQuick
import QtQuick.Controls
import LumenApp

// Section navigation: a vertical icon rail on wide screens, a bottom bar on narrow ones.
Rectangle {
    id: rail

    property int current: 0
    property bool narrow: false
    // Every screen, in StackLayout order. The bar shows the top level; the rest open from More
    // (`under`), which stays lit while one of them is open.
    readonly property var sections: [
        { name: "Home", icon: Theme.icons.home },
        { name: "Lights", icon: Theme.icons.lights },
        { name: "Climate", icon: Theme.icons.climate },
        { name: "Media", icon: Theme.icons.media },
        { name: "Energy", icon: Theme.icons.energy },
        { name: "More", icon: Theme.icons.more },
        { name: "Scenes", icon: Theme.icons.scenes, under: 5 },
        { name: "Automations", icon: Theme.icons.automations, under: 5 },
        { name: "Settings", icon: Theme.icons.settings, under: 5 },
        { name: "Workbench", icon: Theme.icons.workbench, under: 5 },
        { name: "Audit", icon: Theme.icons.audit, under: 5 },
        { name: "Computers", icon: Theme.icons.computers, under: 5 },
    ]
    // The sections on the bar, each with its place in `sections` (the view it opens).
    readonly property var shown: sections.map((s, i) => Object.assign({ index: i }, s))
                                         .filter(s => s.under === undefined)
    // The bar item lit for the open screen: itself, or the one it opens from.
    readonly property int litIndex: sections[current] && sections[current].under !== undefined
                                    ? sections[current].under : current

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

    // Brand: a small bulb, lit while Lumen Hub is reached over DDS and dark glass when it isn't. Lumen
    // reaches the lights only through the hub: DDS or nothing.
    Orb {
        visible: !rail.narrow
        anchors.horizontalCenter: parent.horizontalCenter
        y: 29
        width: 22
        height: 22
        color: Theme.accent
        brightness: 0.6
        lit: App.manager.viaHub
        HoverHandler { id: brandHover }
        ToolTip.visible: brandHover.hovered
        ToolTip.delay: 400
        ToolTip.text: App.manager.viaHub ? (App.hub.viaRelay ? "Connected to Lumen Hub through the relay at " + App.hub.relay
                                                             : "Connected to Lumen Hub")
                                         : App.hub.loading ? "Loading your home from Lumen Hub"
                                         : "Not connected to Lumen Hub"
        Accessible.role: Accessible.StaticText
        Accessible.name: ToolTip.text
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
                readonly property bool active: rail.litIndex === modelData.index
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
}
