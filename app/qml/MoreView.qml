import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// More: the screens that aren't on the bar. The house's own (Scenes, Automations), this device's
// Settings, and the engineering tools, which a wall panel keeps folded away.
Flickable {
    id: view

    property bool narrow: false
    property bool panel: false
    signal openSection(int index)

    contentWidth: width
    contentHeight: column.implicitHeight + topMargin + bottomMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    ColumnLayout {
        id: column
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 860)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 28

        Text {
            text: "More"
            color: Theme.text
            font.family: Theme.fontDisplay
            font.pixelSize: view.narrow ? 32 : Theme.sizeH1
            font.weight: Font.DemiBold
            font.letterSpacing: -0.8
        }

        Group {
            title: "Home"
            Entry {
                section: 6
                glyph: Theme.icons.scenes
                title: "Scenes"
                detail: App.scenes.count === 1 ? "1 scene" : App.scenes.count + " scenes"
            }
            Entry {
                section: 7
                glyph: Theme.icons.automations
                title: "Automations"
                detail: {
                    const n = App.hub.schedules.length
                    return n === 0 ? "Schedules for the lights" : n === 1 ? "1 schedule" : n + " schedules"
                }
            }
            Entry {
                section: 11
                glyph: Theme.icons.computers
                title: "Computers"
                detail: {
                    const all = App.hub.computers || []
                    const missing = all.filter(c => !c.present).length
                    return all.length === 0 ? "Computers running Lumen Agent"
                         : (all.length - missing) + " online" + (missing > 0 ? " · " + missing + " missing" : "")
                }
            }
        }

        Group {
            title: "This device"
            Entry {
                section: 8
                glyph: Theme.icons.settings
                title: "Settings"
                detail: "Lumen Home " + Qt.application.version
            }
        }

        Group {
            id: engineering
            title: "Engineering"
            // On a wall panel, one more tap: tools for looking into the network stay out of the way.
            property bool open: !view.panel
            action: view.panel ? (open ? "Hide" : "Show") : ""
            collapsed: !open
            onActionClicked: open = !open
            Entry {
                section: 9
                glyph: Theme.icons.workbench
                title: "Workbench"
                detail: "Every device, packets, the network"
            }
            Entry {
                section: 10
                glyph: Theme.icons.audit
                title: "Audit"
                detail: "Health, firmware and setup gaps"
            }
        }
    }

    // A heading and its entries on one card. The group's own parts are set through `children`, so
    // only what's written inside a Group goes to the card.
    component Group: ColumnLayout {
        id: group
        property string title
        property string action
        property bool collapsed: false
        signal actionClicked()
        default property alias entries: card.data

        Layout.fillWidth: true
        spacing: 10

        children: [
            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: group.title
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: Theme.sizeH2
                    font.weight: Font.DemiBold
                }
                LumenButton {
                    visible: group.action !== ""
                    text: group.action
                    onClicked: group.actionClicked()
                }
            },
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: card.implicitHeight
                visible: !group.collapsed
                radius: Theme.radiusLg
                color: Theme.alpha(Theme.surface, 0.92)
                border.color: Theme.line
                clip: true
                ColumnLayout {
                    id: card
                    width: parent.width
                    spacing: 0
                }
            }
        ]
    }

    // One screen to open: big enough to tap.
    component Entry: AbstractButton {
        id: entry
        property int section
        property string glyph
        property string title
        property string detail

        Layout.fillWidth: true
        implicitHeight: 72
        focusPolicy: Qt.StrongFocus
        Accessible.name: title
        onClicked: view.openSection(section)

        background: Rectangle {
            color: entry.down ? Theme.raised : entry.hovered ? Qt.rgba(1, 1, 1, 0.03) : "transparent"
            Rectangle { anchors.bottom: parent.bottom; x: 18; width: parent.width - 36; height: 1; color: Theme.line }
            FocusRing { target: entry; radius: Theme.radiusMd }
        }
        contentItem: RowLayout {
            spacing: 16
            Icon {
                Layout.leftMargin: 20
                path: entry.glyph
                color: Theme.accent
            }
            Column {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    text: entry.title
                    color: Theme.text
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeBody
                    font.weight: Font.Medium
                }
                Text {
                    width: parent.width
                    elide: Text.ElideRight
                    text: entry.detail
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeSmall
                }
            }
            Icon {
                Layout.rightMargin: 18
                size: 18
                path: Theme.icons.chevron
                color: Theme.faint
            }
        }
    }
}
