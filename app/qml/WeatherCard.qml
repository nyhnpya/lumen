import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LumenApp

// Weather on Home: a page per area, swiped left and right; the home's own place first. Lumen Hub
// fetches it and keeps the areas, so every Lumen shows the same ones. + adds an area by name; an
// added area can be removed from its page.
Rectangle {
    id: card

    property bool narrow: false
    readonly property var areas: App.hub.weather || []

    implicitHeight: areas.length > 0 ? content.implicitHeight + 36 : empty.implicitHeight + 36
    radius: Theme.radiusLg
    color: Theme.alpha(Theme.surface, 0.92)
    border.color: Theme.line
    clip: true

    // WMO weather codes, as Open-Meteo reports them: words and a line icon.
    function describe(code, isDay) {
        if (code === 0) return { text: isDay ? "Clear" : "Clear night", icon: isDay ? icons.sun : icons.moon }
        if (code === 1) return { text: "Mostly clear", icon: isDay ? icons.partly : icons.moon }
        if (code === 2) return { text: "Partly cloudy", icon: icons.partly }
        if (code === 3) return { text: "Cloudy", icon: icons.cloud }
        if (code === 45 || code === 48) return { text: "Fog", icon: icons.fog }
        if (code >= 51 && code <= 57) return { text: "Drizzle", icon: icons.rain }
        if (code >= 61 && code <= 67) return { text: code >= 65 ? "Heavy rain" : "Rain", icon: icons.rain }
        if (code >= 71 && code <= 77) return { text: "Snow", icon: icons.snow }
        if (code >= 80 && code <= 82) return { text: "Showers", icon: icons.rain }
        if (code === 85 || code === 86) return { text: "Snow showers", icon: icons.snow }
        if (code >= 95) return { text: "Thunderstorms", icon: icons.storm }
        return { text: "—", icon: icons.cloud }
    }
    readonly property var icons: ({
        sun: "M12 7a5 5 0 1 0 0 10a5 5 0 1 0 0-10M12 1.5v2M12 20.5v2M4.6 4.6l1.4 1.4M18 18l1.4 1.4M1.5 12h2M20.5 12h2M4.6 19.4L6 18M18 6l1.4-1.4",
        moon: "M20.5 13.5A8.5 8.5 0 1 1 10.5 3.5a6.5 6.5 0 0 0 10 10z",
        cloud: "M7 18.5h10a4 4 0 0 0 .5-7.97A6 6 0 0 0 6.1 9.6A4.5 4.5 0 0 0 7 18.5z",
        partly: "M8 2.5v1.5M3.2 4.7l1 1M1.5 9.5H3M12.8 4.7l-1 1M4.8 12.6A3.6 3.6 0 1 1 11 7.8M9 20.5h8.5a3.5 3.5 0 0 0 .4-6.98A5 5 0 0 0 8.4 12.4A4 4 0 0 0 9 20.5z",
        rain: "M7 14.5h10a4 4 0 0 0 .5-7.97A6 6 0 0 0 6.1 5.6A4.5 4.5 0 0 0 7 14.5zM8.5 17.5l-1 3M12.5 17.5l-1 3M16.5 17.5l-1 3",
        snow: "M7 14.5h10a4 4 0 0 0 .5-7.97A6 6 0 0 0 6.1 5.6A4.5 4.5 0 0 0 7 14.5zM8 18h.01M12 18h.01M16 18h.01M10 21h.01M14 21h.01",
        storm: "M7 14.5h10a4 4 0 0 0 .5-7.97A6 6 0 0 0 6.1 5.6A4.5 4.5 0 0 0 7 14.5zM13 15.5l-3 3.5h4l-3 3.5",
        fog: "M4 9h16M6 13h12M4 17h16M8 5h8",
        wind: "M3 9h11a3 3 0 1 0-3-3M3 15h15a3 3 0 1 1-3 3M3 12h8",
        drop: "M12 3.5s6 6.5 6 11a6 6 0 0 1-12 0c0-4.5 6-11 6-11z"
    })

    // Times are the area's own: shift by its offset from UTC and read the UTC fields.
    function local(ms, area) { return new Date(ms + (area.utcOffset || 0) * 1000) }
    function hourLabel(ms, area) {
        const h = local(ms, area).getUTCHours()
        return h === 0 ? "12a" : h < 12 ? h + "a" : h === 12 ? "12p" : (h - 12) + "p"
    }
    function dayLabel(ms, area, index) {
        return index === 0 ? "Today" : ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"][local(ms, area).getUTCDay()]
    }
    // Whether the sun is up at a time, from the days' sunrise and sunset.
    function daylight(ms, area) {
        return (area.days || []).some(d => d.sunrise <= ms && ms < d.sunset)
    }
    function deg(v) { return Math.round(v) + "°" }
    function windWord(d) { return ["N", "NE", "E", "SE", "S", "SW", "W", "NW"][Math.round(((d % 360) + 360) % 360 / 45) % 8] }

    // The sky of the area showing, faint, behind everything; it changes as the pages are swiped.
    WeatherSky {
        readonly property var area: card.areas.length > 0 ? card.areas[Math.min(pages.currentIndex, card.areas.length - 1)] : null
        anchors.fill: parent
        visible: area !== null
        code: area ? area.code : 0
        isDay: area ? area.isDay : true
    }

    // Nothing from the hub yet.
    Column {
        id: empty
        visible: card.areas.length === 0
        x: 18; y: 18
        width: parent.width - 36
        spacing: 6
        Text {
            text: "WEATHER"
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeEyebrow
            font.weight: Font.Medium
            font.letterSpacing: 1.4
        }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            text: App.hub.connected ? "Waiting for Lumen Hub's first weather report."
                                    : "Weather comes from Lumen Hub. It will show here as soon as Lumen can reach the hub."
            color: Theme.muted
            font.family: Theme.fontBody
            font.pixelSize: Theme.sizeSmall
        }
    }

    ColumnLayout {
        id: content
        visible: card.areas.length > 0
        x: 18; y: 18
        width: parent.width - 36
        spacing: 10

        SwipeView {
            id: pages
            Layout.fillWidth: true
            // As tall as the page showing.
            Layout.preferredHeight: currentItem ? currentItem.implicitHeight : 1
            clip: true

            Repeater {
                model: card.areas
                delegate: AreaPage {}
            }
        }

        // Which area, and the way to the others.
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            RoundButton {
                visible: !card.narrow && card.areas.length > 1
                enabled: pages.currentIndex > 0
                iconPath: Theme.icons.back
                accessibleName: "Previous area"
                onClicked: pages.decrementCurrentIndex()
            }
            Item { Layout.fillWidth: true }
            PageIndicator {
                count: pages.count
                currentIndex: pages.currentIndex
                interactive: true
                onCurrentIndexChanged: pages.currentIndex = currentIndex
                delegate: Rectangle {
                    required property int index
                    implicitWidth: 8
                    implicitHeight: 8
                    radius: 4
                    color: index === pages.currentIndex ? Theme.accent : Theme.lineHover
                }
            }
            Item { Layout.fillWidth: true }
            RoundButton {
                visible: !card.narrow && card.areas.length > 1
                enabled: pages.currentIndex < pages.count - 1
                iconPath: Theme.icons.chevron
                accessibleName: "Next area"
                onClicked: pages.incrementCurrentIndex()
            }
        }
    }

    // After adding an area, show it once it arrives from the hub.
    property bool showNewest: false
    WeatherAddPopup {
        id: adder
        onAdded: card.showNewest = true
    }
    Connections {
        target: pages
        function onCountChanged() {
            if (card.showNewest && pages.count > 0) {
                card.showNewest = false
                pages.currentIndex = pages.count - 1
            }
        }
    }

    // One area: now, the next hours, the next days.
    component AreaPage: Item {
        id: page
        required property var modelData
        required property int index
        readonly property var a: modelData
        readonly property var now: card.describe(a.code, a.isDay)
        readonly property var today: a.days && a.days.length > 0 ? a.days[0] : null
        // Each page as wide as the view, side by side.
        width: pages.width
        implicitHeight: pageColumn.implicitHeight

        ColumnLayout {
            id: pageColumn
            width: parent.width
            spacing: 14

            // Where, and the area's buttons.
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Column {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        width: parent.width
                        elide: Text.ElideRight
                        text: (page.a.isHome ? "WEATHER AT HOME · " : "WEATHER · ") + page.a.name.toUpperCase()
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeEyebrow
                        font.weight: Font.Medium
                        font.letterSpacing: 1.4
                    }
                    Text {
                        width: parent.width
                        elide: Text.ElideRight
                        visible: text !== ""
                        text: page.a.error !== "" ? page.a.error : page.a.region
                        color: page.a.error !== "" ? Theme.warn : Theme.faint
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeMeta
                    }
                }
                LumenButton {
                    visible: !page.a.isHome
                    kind: "ghost"
                    text: "Remove"
                    onClicked: App.hub.weatherRemove(page.a.id)
                    Accessible.name: "Remove " + page.a.name
                }
                LumenButton {
                    text: "+ Area"
                    onClicked: adder.open()
                    Accessible.name: "Add an area"
                }
            }

            // Now.
            RowLayout {
                Layout.fillWidth: true
                spacing: 16
                Icon {
                    size: 56
                    path: page.now.icon
                    color: Theme.text
                }
                Column {
                    spacing: 0
                    Text {
                        text: card.deg(page.a.temperature)
                        color: Theme.text
                        font.family: Theme.fontDisplay
                        font.pixelSize: 48
                        font.weight: Font.DemiBold
                        font.features: { "tnum": 1 }
                    }
                    Text {
                        text: page.now.text
                        color: Theme.muted
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.sizeSmall
                    }
                }
                Item { Layout.fillWidth: true }
                Column {
                    spacing: 4
                    Detail { text: page.today ? "H " + card.deg(page.today.high) + "  L " + card.deg(page.today.low) : "" }
                    Detail { text: "Feels " + card.deg(page.a.feelsLike) }
                    Detail {
                        text: Math.round(page.a.windSpeed) + (page.a.unit === "F" ? " mph " : " km/h ")
                              + card.windWord(page.a.windDirection) + " · " + Math.round(page.a.humidity) + "%"
                    }
                }
            }

            // The next twelve hours.
            Row {
                Layout.fillWidth: true
                readonly property var hours: (page.a.hours || []).filter(h => h.time >= Date.now() - 3600000).slice(0, 12)
                readonly property real cell: width / Math.max(1, Math.min(12, hours.length))
                visible: hours.length > 0
                Repeater {
                    model: parent.hours.slice(0, card.narrow ? 6 : 12)
                    delegate: Column {
                        required property var modelData
                        required property int index
                        width: (parent.width) / (card.narrow ? 6 : 12)
                        spacing: 4
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: index === 0 ? "Now" : card.hourLabel(modelData.time, page.a)
                            color: Theme.faint
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeMeta
                        }
                        Icon {
                            anchors.horizontalCenter: parent.horizontalCenter
                            size: 22
                            path: card.describe(modelData.code, card.daylight(modelData.time, page.a)).icon
                            color: Theme.muted
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: card.deg(modelData.temperature)
                            color: Theme.text
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                            font.features: { "tnum": 1 }
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: modelData.precipChance >= 20 ? Math.round(modelData.precipChance) + "%" : " "
                            color: Theme.info
                            font.family: Theme.fontBody
                            font.pixelSize: 11
                        }
                    }
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.line }

            // The next five days.
            Column {
                Layout.fillWidth: true
                spacing: 2
                Repeater {
                    model: (page.a.days || []).slice(0, 5)
                    delegate: RowLayout {
                        required property var modelData
                        required property int index
                        width: parent.width
                        height: 34
                        spacing: 12
                        Text {
                            Layout.preferredWidth: 56
                            text: card.dayLabel(modelData.date, page.a, index)
                            color: Theme.text
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                        }
                        Icon {
                            size: 20
                            path: card.describe(modelData.code, true).icon
                            color: Theme.muted
                        }
                        Text {
                            Layout.preferredWidth: 40
                            text: modelData.precipChance >= 20 ? Math.round(modelData.precipChance) + "%" : ""
                            color: Theme.info
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeMeta
                        }
                        Text {
                            Layout.fillWidth: true
                            text: card.describe(modelData.code, true).text
                            elide: Text.ElideRight
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                        }
                        Text {
                            text: card.deg(modelData.low)
                            color: Theme.muted
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.sizeSmall
                            font.features: { "tnum": 1 }
                        }
                        Text {
                            Layout.preferredWidth: 36
                            horizontalAlignment: Text.AlignRight
                            text: card.deg(modelData.high)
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

    component Detail: Text {
        anchors.right: parent ? parent.right : undefined
        color: Theme.muted
        font.family: Theme.fontBody
        font.pixelSize: Theme.sizeSmall
        font.features: { "tnum": 1 }
    }
}
