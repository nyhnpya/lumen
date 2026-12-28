import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Energy: what the house uses, estimated by Lumen Hub from each device's published power figures.
// The whole home's figure first, large (now, today or this month), and under it what makes it up:
// tap a part to break it down further (home → system → room → light), the crumbs lead back up.
// Then the day, week or month by system over time, and a bar per month for the whole home.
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

    // The hub's chart colours, one per system, validated as all pairs on the dark surface (the
    // trend chart's lines can cross any other): Entertainment takes teal, as TV's orange sits too
    // close to Climate's amber. Every row and line is labelled.
    readonly property var systems: [
        { key: "light", name: "Lights", color: "#338ced" },
        { key: "entertainment", name: "Entertainment", color: "#00a888" },
        { key: "climate", name: "Climate", color: "#d28e05" },
        { key: "computer", name: "Computers", color: "#d45bbf" },
    ]
    // A device's system: the TVs, the Apple TVs and the stereo are Entertainment.
    function systemKey(kind) { return ["tv", "appletv", "receiver"].includes(kind) ? "entertainment" : kind }
    function system(kind) {
        return systems.find(s => s.key === systemKey(kind)) || { name: kind, color: Theme.muted }
    }

    // What's measured: watts now, or kWh today or this month.
    property string metric: "watts"
    readonly property var metrics: [
        { key: "watts", name: "Now", home: "right now" },
        { key: "todayKwh", name: "Today", home: "today" },
        { key: "monthKwh", name: "This month", home: "this month" },
    ]
    function amount(v) { return metric === "watts" ? Math.round(v) + " W" : kwh(v) + " kWh" }

    // Where the breakdown is: [] the whole home, then a system ({ key, name }), then for lights a
    // room ({ key, name }).
    property var path: []

    // Each light's room, by the hub's id for it ("lifx-" and the serial in hex).
    readonly property var roomOf: {
        const out = {}
        const tick = [App.rooms.count, App.rooms.deviceCount]   // rebuilt as rooms and lights change
        for (const r of App.rooms.all())
            for (const d of r.devices)
                out["lifx-" + d.serial.replace(/:/g, "").toLowerCase()] = { key: r.assigned ? r.groupId : "", name: r.assigned ? r.name : "No room" }
        return out
    }

    // The level shown: its total and its parts, biggest first. A part with parts of its own drills.
    readonly property var level: {
        const m = metric
        const at = path
        let items = devices.map(d => ({ d: d, sys: system(d.kind), sysKey: systemKey(d.kind),
                                        room: roomOf[d.id] || { key: "", name: "No room" } }))
        let parts = []
        const group = (keyOf, make) => {
            const by = {}
            for (const i of items) {
                const k = keyOf(i)
                if (!by[k]) by[k] = Object.assign(make(i), { key: k, value: 0, count: 0, on: 0 })
                by[k].value += i.d[m] || 0
                by[k].count += 1
                by[k].on += i.d.watts > 0 ? 1 : 0
            }
            return Object.values(by)
        }
        if (at.length === 0) {
            parts = group(i => i.sysKey, i => ({ name: i.sys.name, color: i.sys.color, unit: i.sysKey === "light" ? "light" : "device" }))
            parts.forEach(p => p.drill = p.count > 1 || p.key === "light")
        } else {
            items = items.filter(i => i.sysKey === at[0].key)
            if (at[0].key === "light" && at.length === 1) {
                parts = group(i => i.room.key, i => ({ name: i.room.name, color: i.sys.color, unit: "light" }))
                parts.forEach(p => p.drill = true)
            } else {
                if (at.length > 1)
                    items = items.filter(i => i.room.key === at[1].key)
                parts = items.map(i => ({ key: i.d.id, name: i.d.name, color: i.sys.color, value: i.d[m] || 0,
                                          count: 1, on: i.d.watts > 0 ? 1 : 0, drill: false }))
            }
        }
        parts.sort((a, b) => b.value - a.value || natural(a.name, b.name))
        const sum = parts.reduce((s, p) => s + p.value, 0)
        // The home's own figure is the hub's total; a part's is what its parts add up to.
        const total = at.length === 0 && energy[m] !== undefined ? energy[m] : sum
        return { total: total, sum: sum, parts: parts }
    }
    readonly property real homeTotal: energy[metric] || 0
    // Names in reading order: "Light 2" before "Light 10".
    function natural(a, b) {
        const pad = t => t.replace(/\d+/g, n => n.padStart(8, "0"))
        return pad(a).localeCompare(pad(b))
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

        // The figure, and what makes it up.
        Panel {
            visible: view.has
            Layout.fillWidth: true

            Column {
                width: parent.width
                spacing: 18

                // Where: Home › Lights › Living Room. Every crumb but the last goes back up.
                RowLayout {
                    width: parent.width
                    spacing: 12

                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        Repeater {
                            model: [{ name: "Home" }].concat(view.path)
                            delegate: Row {
                                id: crumb
                                required property var modelData
                                required property int index
                                readonly property bool last: index === view.path.length
                                spacing: 6
                                Text {
                                    visible: crumb.index > 0
                                    text: "›"
                                    color: Theme.faint
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.sizeSmall
                                }
                                Text {
                                    text: crumb.modelData.name
                                    color: crumb.last ? Theme.text : crumbArea.containsMouse ? Theme.text : Theme.accent
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.sizeSmall
                                    font.weight: crumb.last ? Font.Medium : Font.Normal
                                    MouseArea {
                                        id: crumbArea
                                        enabled: !crumb.last
                                        anchors.fill: parent
                                        anchors.margins: -10   // a finger-sized target
                                        hoverEnabled: true
                                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                        onClicked: view.path = view.path.slice(0, crumb.index)
                                    }
                                }
                            }
                        }
                    }
                    // Now, today or this month.
                    Row {
                        spacing: 6
                        Repeater {
                            model: view.metrics
                            delegate: Chip {
                                required property var modelData
                                text: modelData.name
                                selected: view.metric === modelData.key
                                onClicked: view.metric = modelData.key
                            }
                        }
                    }
                }

                // The figure: the home's, or the part's with its share of the home's.
                Column {
                    width: parent.width
                    spacing: 2
                    Text {
                        text: view.amount(view.level.total)
                        color: Theme.text
                        font.family: Theme.fontDisplay
                        font.pixelSize: view.narrow ? 64 : 88
                        font.weight: Font.DemiBold
                        font.letterSpacing: -2
                        font.features: { "tnum": 1 }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: view.path.length === 0
                              ? "The whole home, " + view.metrics.find(x => x.key === view.metric).home
                              : (view.homeTotal > 0 ? Math.round(100 * view.level.total / view.homeTotal) + "% of the home's "
                                                      : "Of the home's ") + view.amount(view.homeTotal)
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeBody
                    }
                }

                // The parts as one bar, each its share; 2 px of surface between them. Tap one to open it.
                Item {
                    id: bar
                    width: parent.width
                    height: 14
                    visible: view.level.sum > 0
                    readonly property var shown: view.level.parts.filter(p => p.value > 0)
                    readonly property real gaps: 2 * Math.max(0, shown.length - 1)

                    Rectangle {   // the track, for a level with nothing in it yet
                        anchors.fill: parent
                        radius: 4
                        color: Theme.line
                    }
                    Row {
                        spacing: 2
                        Repeater {
                            model: bar.shown
                            delegate: Rectangle {
                                required property var modelData
                                required property int index
                                width: Math.max(2, (bar.width - bar.gaps) * modelData.value / view.level.sum)
                                height: bar.height
                                color: modelData.color
                                topLeftRadius: index === 0 ? 4 : 0
                                bottomLeftRadius: index === 0 ? 4 : 0
                                topRightRadius: index === bar.shown.length - 1 ? 4 : 0
                                bottomRightRadius: index === bar.shown.length - 1 ? 4 : 0
                                MouseArea {
                                    anchors.fill: parent
                                    anchors.topMargin: -12
                                    anchors.bottomMargin: -12
                                    enabled: parent.modelData.drill
                                    onClicked: view.path = view.path.concat([{ key: parent.modelData.key, name: parent.modelData.name }])
                                }
                            }
                        }
                    }
                }

                // The parts, biggest first: each its share, its figure, and › when it breaks down further.
                Column {
                    width: parent.width
                    spacing: 0

                    Repeater {
                        model: view.level.parts
                        delegate: Item {
                            id: part
                            required property var modelData
                            readonly property real share: view.level.sum > 0 ? modelData.value / view.level.sum : 0
                            width: parent.width
                            height: 60

                            Rectangle {
                                anchors.fill: parent
                                anchors.leftMargin: -10
                                anchors.rightMargin: -10
                                radius: 10
                                color: partArea.pressed ? Theme.line : partArea.containsMouse && part.modelData.drill ? Qt.rgba(1, 1, 1, 0.03) : "transparent"
                            }
                            Rectangle {   // a hairline between rows
                                width: parent.width
                                height: 1
                                color: Theme.line
                                anchors.bottom: parent.bottom
                            }

                            RowLayout {
                                anchors.fill: parent
                                spacing: 12
                                Rectangle {
                                    width: 10; height: 10; radius: 5
                                    color: part.modelData.color
                                }
                                Column {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    RowLayout {
                                        width: parent.width
                                        spacing: 8
                                        Text {
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                            text: part.modelData.name
                                            color: Theme.text
                                            font.family: Theme.fontBody
                                            font.pixelSize: Theme.sizeBody
                                        }
                                        Text {
                                            // How many it's made of; a light that's off still draws a little.
                                            text: part.modelData.drill
                                                  ? part.modelData.count + " " + part.modelData.unit + (part.modelData.count === 1 ? "" : "s")
                                                  : view.metric === "watts" && part.modelData.value === 0 ? "off" : ""
                                            color: Theme.faint
                                            font.family: Theme.fontBody
                                            font.pixelSize: Theme.sizeMeta
                                        }
                                    }
                                    // Its share of this level.
                                    Rectangle {
                                        width: parent.width
                                        height: 4
                                        radius: 2
                                        color: Theme.line
                                        Rectangle {
                                            visible: part.share > 0
                                            width: Math.max(4, parent.width * part.share)
                                            height: 4
                                            radius: 2
                                            color: part.modelData.color
                                        }
                                    }
                                }
                                Text {
                                    Layout.preferredWidth: 48
                                    horizontalAlignment: Text.AlignRight
                                    text: Math.round(100 * part.share) + "%"
                                    color: Theme.muted
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.sizeSmall
                                    font.features: { "tnum": 1 }
                                }
                                Text {
                                    Layout.preferredWidth: view.narrow ? 76 : 96
                                    horizontalAlignment: Text.AlignRight
                                    text: view.amount(part.modelData.value)
                                    color: Theme.text
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.sizeSmall
                                    font.weight: Font.Medium
                                    font.features: { "tnum": 1 }
                                }
                                Text {
                                    Layout.preferredWidth: 14
                                    text: part.modelData.drill ? "›" : ""
                                    color: Theme.muted
                                    font.family: Theme.fontBody
                                    font.pixelSize: 20
                                }
                            }
                            MouseArea {
                                id: partArea
                                anchors.fill: parent
                                enabled: part.modelData.drill
                                hoverEnabled: true
                                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                onClicked: view.path = view.path.concat([{ key: part.modelData.key, name: part.modelData.name }])
                            }
                        }
                    }
                }
            }
        }

        // Use over time, by system: the day by hour, the week and month by day.
        Panel {
            visible: view.has
            Layout.fillWidth: true
            EnergyTrend {
                width: parent.width
                systems: view.systems
            }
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
                        text: "BY MONTH · WHOLE HOME"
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
    }
}
