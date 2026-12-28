import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import LumenApp

// Energy over time, by system: the last 24 hours by hour, the last 7 days or the last 30 days by
// day, a line per system in its colour, to see the trends. Touch the chart anywhere for that hour or
// day: its total, and each system's figure in the legend; the latest is shown first. From Lumen
// Hub's home_energy_history.
Item {
    id: trend

    property var systems: []                    // EnergyView's: { key, name, color }
    property string range: "day"
    readonly property var history: (App.hub.energyHistory || {})[range] || null
    readonly property var periods: history ? history.periods : []
    property int picked: -1
    readonly property int shown: picked >= 0 && picked < periods.length ? picked : periods.length - 1
    onRangeChanged: picked = -1

    // The systems in this order, always: the colour follows the system, never its rank.
    readonly property var order: ["climate", "light", "entertainment", "computer", "other"]
    readonly property var otherSystem: ({ key: "other", name: "Other", color: "#8b919c" })
    function systemOf(key) { return systems.find(s => s.key === key) || otherSystem }
    function keyOf(kind) {
        const key = ["tv", "appletv", "receiver"].includes(kind) ? "entertainment" : kind
        return order.includes(key) ? key : "other"
    }
    // A period's parts: [{ key, kwh }], those with none left out.
    function partsOf(p) {
        const sums = {}
        for (const kind in p.kinds)
            sums[keyOf(kind)] = (sums[keyOf(kind)] || 0) + p.kinds[kind]
        return order.filter(k => (sums[k] || 0) > 0).map(k => ({ key: k, kwh: sums[k] }))
    }
    readonly property var stacks: periods.map(p => partsOf(p))
    // The systems that used anything in the range, for the legend and the lines.
    readonly property var present: order.filter(k => stacks.some(s => s.some(x => x.key === k)))
    // A line per system: its use in each period (0 where it used none).
    readonly property var series: present.map(k => ({ key: k, values: stacks.map(s => { const x = s.find(y => y.key === k); return x ? x.kwh : 0 }) }))
    // Which lines get their name at their end: those whose ends sit at least `gap` px from every
    // other's (nudging names apart would detach them; the legend names the rest).
    function namedEnds(yOf, gap) {
        const ends = series.map(s => ({ key: s.key, y: yOf(s.values[s.values.length - 1]) }))
        return ends.filter(e => ends.every(o => o.key === e.key || Math.abs(o.y - e.y) >= gap))
    }

    function kwh(v) { return v >= 100 ? Math.round(v).toString() : v >= 10 ? v.toFixed(1) : v.toFixed(2) }
    function niceStep(max) {
        const raw = Math.max(max, 0.001) / 4
        const p = Math.pow(10, Math.floor(Math.log10(raw)))
        const f = raw / p
        return (f <= 1 ? 1 : f <= 2 ? 2 : f <= 5 ? 5 : 10) * p
    }
    function when(p, full) {
        const d = new Date(p.start)
        if (history.by === "hour")
            return full ? Qt.formatDateTime(d, "ddd h AP") : Qt.formatTime(d, "h AP")
        return full ? Qt.formatDate(d, "dddd, MMMM d") : range === "week" ? Qt.formatDate(d, "ddd") : Qt.formatDate(d, "d")
    }
    // Which columns get a label under them: every one for a week, else spaced so they fit.
    function labelled(i) {
        if (range === "week")
            return true
        const every = range === "day" ? 6 : 5
        return (periods.length - 1 - i) % every === 0
    }

    implicitHeight: content.implicitHeight

    ColumnLayout {
        id: content
        width: parent.width
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                Layout.fillWidth: true
                text: "OVER TIME · BY SYSTEM"
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeEyebrow
                font.weight: Font.Medium
                font.letterSpacing: 1.4
            }
            Row {
                spacing: 6
                Repeater {
                    model: [{ key: "day", name: "Day" }, { key: "week", name: "Week" }, { key: "month", name: "Month" }]
                    delegate: Chip {
                        required property var modelData
                        text: modelData.name
                        selected: trend.range === modelData.key
                        onClicked: trend.range = modelData.key
                    }
                }
            }
        }

        Text {
            visible: trend.periods.length === 0
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Waiting for Lumen Hub to send its history."
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }

        // The hour or day looked at: when, and its total.
        Row {
            visible: trend.shown >= 0
            spacing: 10
            Text {
                anchors.baseline: total.baseline
                text: trend.shown >= 0 ? trend.when(trend.periods[trend.shown], true)
                                         + (trend.shown === trend.periods.length - 1 ? " · so far" : "") : ""
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeSmall
            }
            Text {
                id: total
                text: trend.shown >= 0 ? trend.kwh(trend.periods[trend.shown].kwh) + " kWh" : ""
                color: Theme.text
                font.family: Theme.fontBody
                font.pixelSize: Theme.sizeBody
                font.weight: Font.DemiBold
            }
        }

        Item {
            id: chart
            visible: trend.periods.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: 220
            readonly property real axisWidth: 44
            readonly property real pad: 8                      // keeps the end dots inside
            readonly property real plotHeight: height - 24
            readonly property real plotWidth: width - axisWidth - 2 * pad
            readonly property real peak: Math.max(...trend.series.map(s => Math.max(...s.values)), 0.001)
            readonly property real step: trend.niceStep(peak)
            readonly property real max: Math.ceil(peak / step) * step
            function xAt(i) { return axisWidth + pad + (trend.periods.length > 1 ? i * plotWidth / (trend.periods.length - 1) : plotWidth / 2) }
            function yAt(v) { return plotHeight - v / max * plotHeight }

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
                        text: trend.kwh(index * chart.step)
                        color: Theme.faint
                        font.family: Theme.fontBody
                        font.pixelSize: 11
                        font.features: { "tnum": 1 }
                    }
                }
            }

            // When, under the plot.
            Repeater {
                model: trend.periods.length
                delegate: Text {
                    required property int index
                    visible: trend.labelled(index)
                    x: chart.xAt(index) - width / 2
                    y: chart.plotHeight + 6
                    text: trend.when(trend.periods[index], false)
                    color: index === trend.shown ? Theme.text : Theme.faint
                    font.family: Theme.fontBody
                    font.pixelSize: 11
                }
            }

            // The point looked at: a hairline across the plot.
            Rectangle {
                visible: trend.shown >= 0
                x: chart.xAt(trend.shown)
                width: 1
                height: chart.plotHeight
                color: Theme.lineStrong
            }

            // A line per system, 2 px, in its colour.
            Repeater {
                model: trend.series
                delegate: Shape {
                    required property var modelData
                    anchors.fill: parent
                    // Smoothed by multisampling; the curve renderer drew these wrongly on the Pi's Qt.
                    layer.enabled: true
                    layer.samples: 4
                    ShapePath {
                        strokeColor: trend.systemOf(modelData.key).color
                        strokeWidth: 2
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        PathPolyline {
                            path: modelData.values.map((v, i) => Qt.point(chart.xAt(i), chart.yAt(v)))
                        }
                    }
                }
            }

            // Names at the lines' ends, where they sit apart.
            Repeater {
                model: trend.namedEnds(v => chart.yAt(v), 16)
                delegate: Text {
                    required property var modelData
                    x: chart.xAt(trend.periods.length - 1) - width - 10
                    y: modelData.y - height - 2
                    text: trend.systemOf(modelData.key).name
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: 11
                }
            }

            // Each line's dot at the point looked at, ringed in the surface so crossing lines stay apart.
            Repeater {
                model: trend.shown >= 0 ? trend.series : []
                delegate: Rectangle {
                    required property var modelData
                    width: 12
                    height: 12
                    radius: 6
                    x: chart.xAt(trend.shown) - 6
                    y: chart.yAt(modelData.values[trend.shown]) - 6
                    color: trend.systemOf(modelData.key).color
                    border.color: Theme.surface
                    border.width: 2
                }
            }

            // Touch or point anywhere on the plot: the nearest hour or day.
            MouseArea {
                x: chart.axisWidth
                width: chart.width - chart.axisWidth
                height: chart.plotHeight
                hoverEnabled: true
                function pick(mx) {
                    const n = trend.periods.length
                    if (n > 0)
                        trend.picked = Math.max(0, Math.min(n - 1, Math.round((mx - chart.pad) / Math.max(1, chart.plotWidth) * (n - 1))))
                }
                onPressed: mouse => pick(mouse.x)
                onPositionChanged: mouse => pick(mouse.x)
            }
        }

        // The legend: every system in the range, with its figure for the hour or day looked at.
        Flow {
            visible: trend.periods.length > 0
            Layout.fillWidth: true
            spacing: 18
            Repeater {
                model: trend.present
                delegate: Row {
                    required property var modelData
                    readonly property var part: trend.shown >= 0 ? (trend.stacks[trend.shown] || []).find(x => x.key === modelData) : undefined
                    spacing: 6
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 10
                        height: 10
                        radius: 2
                        color: trend.systemOf(modelData).color
                    }
                    Text {
                        text: trend.systemOf(modelData).name
                        color: Theme.text
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                    Text {
                        text: parent.part ? trend.kwh(parent.part.kwh) + " kWh" : "—"
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                        font.features: { "tnum": 1 }
                    }
                }
            }
        }
    }
}
