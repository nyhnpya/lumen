import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Energy: what the house uses, estimated by Lumen Hub from each device's published power figures.
// Now, today and this month; a bar per month; and each device's share of this month.
Flickable {
    id: view

    property bool narrow: false

    contentWidth: width
    contentHeight: column.implicitHeight + topMargin + bottomMargin
    topMargin: narrow ? 20 : 28
    bottomMargin: narrow ? 110 : 80
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    readonly property var energy: App.hub.energy || ({})
    readonly property bool has: energy.watts !== undefined
    readonly property var months: energy.months || []
    readonly property var devices: energy.devices || []
    // The month the chart points at: the latest unless one is tapped.
    property int picked: -1
    readonly property int shownMonth: picked >= 0 && picked < months.length ? picked : months.length - 1

    // The hub's chart colours (validated together on the dark surface), one per system. Computers'
    // magenta adds no pair harder to tell apart than TV and Climate already are; every row is labelled.
    readonly property var systems: [
        { key: "light", name: "Lights", color: "#338ced" },
        { key: "tv", name: "TV", color: "#e76624" },
        { key: "receiver", name: "Stereo", color: "#00a888" },
        { key: "climate", name: "Climate", color: "#d28e05" },
        { key: "computer", name: "Computers", color: "#d45bbf" },
    ]
    function system(kind) {
        return systems.find(s => s.key === (kind === "appletv" ? "tv" : kind)) || { name: kind, color: Theme.muted }
    }

    function kwh(v) { return v >= 100 ? Math.round(v).toString() : v >= 10 ? v.toFixed(1) : v.toFixed(2) }
    function monthName(m, full) {
        const [y, mo] = m.split("-").map(Number)
        return Qt.formatDate(new Date(y, mo - 1, 1), full ? "MMMM yyyy" : "MMM")
    }
    // A round step for the axis: 1, 2 or 5 times a power of ten, about four lines.
    function niceStep(max) {
        const raw = Math.max(max, 0.001) / 4
        const p = Math.pow(10, Math.floor(Math.log10(raw)))
        const f = raw / p
        return (f <= 1 ? 1 : f <= 2 ? 2 : f <= 5 ? 5 : 10) * p
    }

    ColumnLayout {
        id: column
        width: Math.min(view.width - 2 * (view.narrow ? Theme.gutterNarrow : Theme.gutter), 1240)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 28

        Column {
            Layout.fillWidth: true
            spacing: 4
            Text {
                text: "ESTIMATED FROM PUBLISHED POWER FIGURES · BY LUMEN HUB"
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeEyebrow
                font.letterSpacing: 1.4
            }
            Text {
                text: "Energy"
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: view.narrow ? 32 : Theme.sizeH1
                font.weight: Font.DemiBold
                font.letterSpacing: -0.8
            }
        }

        Text {
            visible: !view.has
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: App.hub.connected ? "Waiting for Lumen Hub's first energy report."
                                    : "Energy comes from Lumen Hub. It will show here as soon as Lumen can reach the hub."
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeBody
        }

        // The three numbers.
        Row {
            visible: view.has
            spacing: view.narrow ? 28 : 48
            Stat { value: Math.round(view.energy.watts || 0) + " W"; label: "right now" }
            Stat { value: view.kwh(view.energy.todayKwh || 0) + " kWh"; label: "today" }
            Stat { value: view.kwh(view.energy.monthKwh || 0) + " kWh"; label: "this month" }
        }

        // A bar per month. Tap one for its total.
        Panel {
            visible: view.has && view.months.length > 0
            Layout.fillWidth: true

            Column {
                width: parent.width
                spacing: 14

                RowLayout {
                    width: parent.width
                    Text {
                        Layout.fillWidth: true
                        text: "BY MONTH"
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeEyebrow
                        font.weight: Font.Medium
                        font.letterSpacing: 1.4
                    }
                    Text {
                        visible: view.shownMonth >= 0
                        text: view.shownMonth >= 0
                              ? view.monthName(view.months[view.shownMonth].month, true) + " · "
                                + view.kwh(view.months[view.shownMonth].kwh) + " kWh"
                              : ""
                        color: Theme.text
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                        font.weight: Font.Medium
                        font.features: { "tnum": 1 }
                    }
                }

                Item {
                    id: chart
                    width: parent.width
                    height: 220
                    readonly property real axisWidth: 44
                    readonly property real plotHeight: height - 24
                    readonly property real peak: Math.max(...view.months.map(m => m.kwh), 0.001)
                    readonly property real step: view.niceStep(peak)
                    readonly property real max: Math.ceil(peak / step) * step
                    readonly property real slot: (width - axisWidth) / Math.max(1, view.months.length)

                    // Recessive grid and its values.
                    Repeater {
                        model: Math.round(chart.max / chart.step) + 1
                        delegate: Item {
                            required property int index
                            y: chart.plotHeight - index * chart.step / chart.max * chart.plotHeight
                            width: chart.width
                            Rectangle { x: chart.axisWidth; width: chart.width - chart.axisWidth; height: 1; color: Theme.line }
                            Text {
                                width: chart.axisWidth - 8
                                y: -height / 2
                                horizontalAlignment: Text.AlignRight
                                text: view.kwh(index * chart.step)
                                color: Theme.faint
                                font.family: Theme.fontBody
                                font.pixelSize: 11
                                font.features: { "tnum": 1 }
                            }
                        }
                    }

                    Repeater {
                        model: view.months
                        delegate: Item {
                            id: slot
                            required property var modelData
                            required property int index
                            readonly property bool chosen: index === view.shownMonth
                            x: chart.axisWidth + index * chart.slot
                            width: chart.slot
                            height: chart.height

                            // No bar for a month with nothing recorded (before tracking began).
                            Rectangle {
                                visible: slot.modelData.kwh > 0
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: Math.min(28, chart.slot * 0.6)
                                height: Math.max(2, slot.modelData.kwh / chart.max * chart.plotHeight)
                                y: chart.plotHeight - height
                                topLeftRadius: 4
                                topRightRadius: 4
                                color: Theme.accent
                                opacity: slot.chosen ? 1 : 0.55
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: chart.plotHeight + 6
                                text: view.monthName(slot.modelData.month, false)
                                color: slot.chosen ? Theme.text : Theme.faint
                                font.family: Theme.fontBody
                                font.pixelSize: 11
                            }
                            // The whole column is the target, not just the bar.
                            MouseArea {
                                anchors.fill: parent
                                onClicked: view.picked = slot.index
                            }
                        }
                    }
                }
            }
        }

        // Each device's share of this month, biggest first.
        Panel {
            visible: view.has && view.devices.length > 0
            Layout.fillWidth: true

            Column {
                width: parent.width
                spacing: 4

                RowLayout {
                    width: parent.width
                    height: 32
                    Text {
                        Layout.fillWidth: true
                        text: "THIS MONTH BY DEVICE"
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeEyebrow
                        font.weight: Font.Medium
                        font.letterSpacing: 1.4
                    }
                    // Legend: the systems' colours, each named.
                    Row {
                        spacing: 14
                        Repeater {
                            model: view.systems
                            delegate: Row {
                                required property var modelData
                                spacing: 6
                                Rectangle {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 8; height: 8; radius: 4
                                    color: modelData.color
                                }
                                Text {
                                    text: modelData.name
                                    color: Theme.muted
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.sizeMeta
                                }
                            }
                        }
                    }
                }

                Repeater {
                    model: view.devices
                    delegate: Item {
                        id: line
                        required property var modelData
                        readonly property var sys: view.system(modelData.kind)
                        readonly property real most: view.devices.length > 0 ? Math.max(view.devices[0].monthKwh, 0.001) : 1
                        width: parent.width
                        height: 52

                        RowLayout {
                            anchors.fill: parent
                            spacing: 12
                            Rectangle {
                                width: 10; height: 10; radius: 5
                                color: line.sys.color
                            }
                            Column {
                                Layout.fillWidth: true
                                spacing: 6
                                Text {
                                    width: parent.width
                                    elide: Text.ElideRight
                                    text: line.modelData.name
                                    color: Theme.text
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.sizeSmall
                                }
                                // Magnitude against the biggest user, in the device's system colour.
                                Rectangle {
                                    width: parent.width
                                    height: 4
                                    radius: 2
                                    color: Theme.line
                                    Rectangle {
                                        width: Math.max(4, parent.width * line.modelData.monthKwh / line.most)
                                        height: 4
                                        radius: 2
                                        color: line.sys.color
                                    }
                                }
                            }
                            Text {
                                Layout.preferredWidth: 70
                                horizontalAlignment: Text.AlignRight
                                text: line.modelData.watts > 0 ? Math.round(line.modelData.watts) + " W" : "off"
                                color: line.modelData.watts > 0 ? Theme.muted : Theme.faint
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeSmall
                                font.features: { "tnum": 1 }
                            }
                            Text {
                                Layout.preferredWidth: 90
                                horizontalAlignment: Text.AlignRight
                                text: view.kwh(line.modelData.monthKwh) + " kWh"
                                color: Theme.text
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.sizeSmall
                                font.weight: Font.Medium
                                font.features: { "tnum": 1 }
                            }
                        }
                    }
                }
            }
        }
    }

    component Stat: Column {
        property string value
        property string label
        spacing: 2
        Text {
            text: parent.value
            color: Theme.text
            font.family: Theme.fontDisplay
            font.pixelSize: 28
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
