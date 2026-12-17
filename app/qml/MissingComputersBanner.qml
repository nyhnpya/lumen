import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// A computer running Lumen Agent has gone missing (Lumen Hub stopped hearing from it): which ones,
// since when. Tap to see them on the Computers screen, where a retired one can be forgotten.
AbstractButton {
    id: banner

    readonly property var missing: (App.hub.computers || []).filter(c => !c.present)

    // Re-evaluated now and then so "since 5 min" moves on.
    property double now: Date.now()
    Timer { interval: 30000; running: banner.visible; repeat: true; onTriggered: banner.now = Date.now() }

    function ago(ms) {
        const s = Math.max(0, Math.round((now - ms) / 1000))
        return s < 90 ? "just now" : s < 5400 ? Math.round(s / 60) + " min ago"
             : s < 129600 ? Math.round(s / 3600) + " h ago" : Math.round(s / 86400) + " days ago"
    }

    visible: App.hub.connected && missing.length > 0
    implicitHeight: visible ? row.implicitHeight + 28 : 0
    focusPolicy: Qt.StrongFocus
    Accessible.name: text.text

    background: Rectangle {
        radius: Theme.radiusMd
        color: Theme.alpha(Theme.warn, banner.down ? 0.16 : 0.1)
        border.color: Theme.alpha(Theme.warn, 0.45)
        FocusRing { target: banner; radius: Theme.radiusMd }
    }
    contentItem: Item {
        RowLayout {
            id: row
            x: 16 - banner.leftPadding
            width: banner.width - 32
            anchors.verticalCenter: parent.verticalCenter
            spacing: 12
            Rectangle {
                width: 8; height: 8; radius: 4
                color: Theme.warn
            }
            Text {
                id: text
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: banner.missing.length === 1
                      ? banner.missing[0].name + " is missing: Lumen Hub last heard from it " + banner.ago(banner.missing[0].lastSeen) + "."
                      : banner.missing.length + " computers are missing: " + banner.missing.map(c => c.name).join(", ") + "."
                color: Theme.text
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
            }
            Icon {
                size: 16
                path: Theme.icons.chevron
                color: Theme.muted
            }
        }
    }
    padding: 0
}
