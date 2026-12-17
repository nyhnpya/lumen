import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Audit: fleet health. A summary, then problems grouped by kind with what to do about each (worst
// first), then every light in a table. Tapping a light opens it in the Workbench.
Flickable {
    id: view

    property bool narrow: false
    signal openInWorkbench(var device)

    contentWidth: width
    contentHeight: column.implicitHeight + topMargin + bottomMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    readonly property var audit: App.audit
    function tone(severity) {
        return severity === "critical" ? Theme.crit : severity === "warning" ? Theme.warn
             : severity === "info" ? Theme.info : Theme.ok
    }

    ColumnLayout {
        id: column
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 1240)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 28

        // Head: title on the left, totals on the right; stacks when narrow.
        GridLayout {
            Layout.fillWidth: true
            columns: view.narrow ? 1 : 2
            rowSpacing: 16

            Column {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBottom
                spacing: 4
                Text {
                    text: "FLEET HEALTH"
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Theme.sizeEyebrow
                    font.letterSpacing: 1.4
                }
                Text {
                    text: view.audit.critical ? "Needs attention."
                        : view.audit.warnings ? "Mostly healthy."
                        : App.rooms.deviceCount ? "All healthy." : "Looking for lights…"
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: view.narrow ? 32 : Theme.sizeH1
                    font.weight: Font.DemiBold
                    font.letterSpacing: -0.8
                }
            }

            Row {
                Layout.alignment: Qt.AlignBottom | (view.narrow ? Qt.AlignLeft : Qt.AlignRight)
                spacing: 28
                Stat { value: view.audit.healthy; label: "healthy"; valueColor: Theme.ok }
                Stat { value: view.audit.warnings; label: view.audit.warnings === 1 ? "warning" : "warnings"; valueColor: view.audit.warnings ? Theme.warn : Theme.text }
                Stat { value: view.audit.critical; label: "critical"; valueColor: view.audit.critical ? Theme.crit : Theme.text }
                Stat { visible: view.audit.remembered > 0; value: view.audit.remembered; label: "not seen"; valueColor: Theme.muted }
            }
        }

        Text {
            visible: !view.audit.cloudChecked
            Layout.fillWidth: true
            Layout.topMargin: -12
            wrapMode: Text.Wrap
            text: "Sign in to LIFX Cloud in Settings to also check which lights Alexa and the LIFX app can see."
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }

        // Issues, worst first.
        Repeater {
            model: view.audit.issues
            delegate: Panel {
                id: issue
                required property var modelData
                Layout.fillWidth: true
                border.color: modelData.severity === "critical" ? Theme.alpha(Theme.crit, 0.35) : Theme.line

                ColumnLayout {
                    width: parent.width
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Rectangle {
                            width: 10; height: 10; radius: 5
                            color: view.tone(issue.modelData.severity)
                        }
                        Text {
                            Layout.fillWidth: true
                            text: issue.modelData.title
                            color: Theme.text
                            font.family: Theme.fontDisplay
                            font.pixelSize: Theme.sizeH2
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                        Pill {
                            text: issue.modelData.severity === "critical" ? "Critical"
                                : issue.modelData.severity === "warning" ? "Warning" : "Tidy-up"
                            tone: view.tone(issue.modelData.severity)
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: issue.modelData.advice
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                        lineHeight: 1.2
                    }
                    // The lights it applies to; tap one to open it in the Workbench. Long lists show
                    // the first few until expanded.
                    Item {
                        id: chipBox
                        Layout.fillWidth: true
                        implicitHeight: chips.height
                        readonly property int limit: 8
                        property bool showAll: false
                        readonly property var shown: showAll ? issue.modelData.lights : issue.modelData.lights.slice(0, limit)
                        Flow {
                            id: chips
                            width: parent.width
                            spacing: 6
                            Repeater {
                                model: chipBox.shown
                                delegate: Row {
                                    id: light
                                    required property var modelData
                                    spacing: 2
                                    Chip {
                                        text: light.modelData.label + (light.modelData.detail ? " · " + light.modelData.detail : "")
                                              + (light.modelData.room ? "  —  " + light.modelData.room : "")
                                        onClicked: view.openInWorkbench(light.modelData.device)
                                        ToolTip.visible: hovered
                                        ToolTip.delay: 600
                                        ToolTip.text: "Open in Workbench"
                                    }
                                    // Lights not seen since Lumen started can be forgotten from here.
                                    Chip {
                                        visible: issue.modelData.kind === "notSeen"
                                        text: "Forget"
                                        onClicked: App.manager.forget(light.modelData.serial)
                                        ToolTip.visible: hovered
                                        ToolTip.delay: 600
                                        ToolTip.text: "For a light you've removed or replaced. If it answers again, Lumen Home adds it back."
                                        Accessible.name: "Forget " + light.modelData.label
                                    }
                                }
                            }
                            Chip {
                                visible: issue.modelData.lights.length > chipBox.limit
                                text: chipBox.showAll ? "Show fewer" : "+ " + (issue.modelData.lights.length - chipBox.limit) + " more"
                                onClicked: chipBox.showAll = !chipBox.showAll
                            }
                        }
                    }
                }
            }
        }

        Text {
            visible: view.audit.issues.length === 0 && App.rooms.deviceCount > 0
            text: "Nothing to fix. Every light is responding, with good signal and current firmware."
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeBody
        }

        // Every light.
        Text {
            Layout.topMargin: 8
            visible: view.audit.lights.length > 0
            text: "EVERY LIGHT"
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeEyebrow
            font.weight: Font.Medium
            font.letterSpacing: 1.4
        }

        Panel {
            visible: view.audit.lights.length > 0
            Layout.fillWidth: true
            padding: 6

            Column {
                id: table
                width: parent.width

                // Column widths: name and findings stretch; the rest are fixed. Narrow screens keep
                // name, signal and status.
                readonly property real w: width - 24
                readonly property bool wide: !view.narrow
                readonly property real cSignal: 92
                readonly property real cFirmware: 84
                readonly property real cUptime: 92
                readonly property real cMissed: 74
                readonly property real cCloud: 84
                readonly property real fixed: cSignal + (wide ? cFirmware + cUptime + cMissed + cCloud : 0)
                readonly property real cName: (w - fixed) * (wide ? 0.34 : 0.5)
                readonly property real cStatus: w - fixed - cName

                TableRow {
                    header: true
                    cells: ["Light", "Signal", "Firmware", "Uptime", "Missed", "Cloud", "Findings"]
                }
                Repeater {
                    model: view.audit.lights
                    delegate: TableRow {
                        required property var modelData
                        readonly property var d: modelData.device
                        row: modelData
                        cells: [
                            modelData.label + (modelData.room ? "\n" + modelData.room : ""),
                            d.online && d.rssi ? d.rssi + " dBm" : "—",
                            d.firmware || "—",
                            modelData.uptimeMs >= 0 ? view.uptime(modelData.uptimeMs) : "—",
                            modelData.missedPercent >= 0 ? modelData.missedPercent.toFixed(modelData.missedPercent < 10 && modelData.missedPercent > 0 ? 1 : 0) + "%" : "—",
                            modelData.cloud === "linked" ? "Linked" : modelData.cloud === "offline" ? "Offline"
                                : modelData.cloud === "missing" ? "Missing" : "—",
                            modelData.findings.length ? modelData.findings.join(" · ") : "Healthy"
                        ]
                    }
                }
            }
        }
    }

    // Signal colour by the Audit thresholds in Settings.
    function signalTone(d) {
        if (!d.online || !d.rssi)
            return Theme.muted
        App.config.revision
        return d.rssi < App.config.value("auditVeryWeakSignalDbm") ? Theme.crit
             : d.rssi < App.config.value("auditWeakSignalDbm") ? Theme.warn : Theme.text
    }

    function uptime(ms) {
        const min = Math.floor(ms / 60000)
        if (min < 60) return min + " min"
        const h = Math.floor(min / 60)
        if (h < 48) return h + " h"
        return Math.floor(h / 24) + " days"
    }

    component TableRow: Rectangle {
        id: tr
        property bool header: false
        property var row: null
        property var cells: []
        readonly property string severity: row ? row.severity : ""

        width: table.width
        height: header ? 34 : Math.max(44, nameText.implicitHeight + 16)
        radius: Theme.radiusSm
        color: !header && hover.containsMouse ? Qt.rgba(1, 1, 1, 0.04) : "transparent"

        MouseArea {
            id: hover
            anchors.fill: parent
            enabled: !tr.header
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: view.openInWorkbench(tr.row.device)
        }

        Row {
            x: 12
            anchors.verticalCenter: parent.verticalCenter

            Row {
                width: table.cName
                spacing: 8
                Rectangle {
                    visible: !tr.header
                    anchors.verticalCenter: parent.verticalCenter
                    width: 8; height: 8; radius: 4
                    color: view.tone(tr.severity)
                }
                Text {
                    id: nameText
                    width: parent.width - 16
                    text: tr.cells[0]
                    elide: Text.ElideRight
                    maximumLineCount: 2
                    color: tr.header ? Theme.muted : Theme.text
                    font.family: Theme.fontBody
                    font.pixelSize: tr.header ? Theme.sizeMeta : Theme.sizeSmall
                    font.weight: tr.header ? Font.Normal : Font.Medium
                }
            }
            Cell { header: tr.header; width: table.cSignal; text: tr.cells[1]; tone: tr.header ? Theme.muted : view.signalTone(tr.row.device) }
            Cell { header: tr.header; visible: table.wide; width: table.cFirmware; text: tr.cells[2]; tone: !tr.header && tr.row.device.firmwareBehind ? Theme.warn : Theme.text }
            Cell { header: tr.header; visible: table.wide; width: table.cUptime; text: tr.cells[3] }
            Cell { header: tr.header; visible: table.wide; width: table.cMissed; text: tr.cells[4] }
            Cell { header: tr.header; visible: table.wide; width: table.cCloud; text: tr.cells[5]; tone: tr.cells[5] === "Offline" || tr.cells[5] === "Missing" ? Theme.warn : Theme.text }
            Cell { header: tr.header; mono: false; width: table.cStatus; text: tr.cells[6]; tone: tr.severity ? Theme.muted : Theme.ok }
        }
    }

    // A table cell; `header` styles it as a column heading.
    component Cell: Text {
        property bool header: false
        property bool mono: true
        property color tone: Theme.text
        color: header ? Theme.muted : tone
        font.family: header || !mono ? Theme.fontBody : Theme.fontMono
        font.pixelSize: Theme.sizeMeta
        font.features: { "tnum": 1 }
        anchors.verticalCenter: parent ? parent.verticalCenter : undefined
        elide: Text.ElideRight
        rightPadding: 8
    }

    component Stat: Column {
        property int value
        property string label
        property color valueColor: Theme.text
        spacing: 2
        Text {
            text: parent.value
            color: parent.valueColor
            font.family: Theme.fontDisplay
            font.pixelSize: 24
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
        }
        Text {
            text: parent.label
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeMeta
        }
    }
}
