import QtQuick
import QtQuick.Shapes
import LumenApp

// A faint sky behind the weather: a sun's glow, stars, drifting cloud, rain, snow, a storm's flash
// or fog, from the WMO code Open-Meteo reports. Kept well under the text, inset from the card's
// rounded corners, and still unless it's on screen.
Item {
    id: sky

    property int code: 0
    property bool isDay: true

    readonly property bool running: visible && Qt.application.state === Qt.ApplicationActive
    readonly property bool clear: code <= 1
    readonly property bool cloudy: code === 2 || code === 3 || (code >= 45 && code <= 99)
    readonly property bool foggy: code === 45 || code === 48
    readonly property bool rainy: (code >= 51 && code <= 67) || (code >= 80 && code <= 82) || code >= 95
    readonly property bool snowy: (code >= 71 && code <= 77) || code === 85 || code === 86
    readonly property bool stormy: code >= 95
    readonly property real heavy: code === 3 || rainy || snowy ? 1 : 0.6

    // A soft round light: a colour fading to nothing at its edge. Stretch it with yStretch.
    component Soft: Shape {
        id: soft
        property color tint: "white"
        property real strength: 0.1
        property real yStretch: 1
        transform: Scale { origin.y: soft.height / 2; yScale: soft.yStretch }
        ShapePath {
            strokeWidth: -1
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: soft.width / 2
                centerY: soft.height / 2
                centerRadius: soft.width / 2
                focalX: centerX
                focalY: centerY
                GradientStop { position: 0; color: Qt.rgba(soft.tint.r, soft.tint.g, soft.tint.b, soft.strength) }
                GradientStop { position: 0.55; color: Qt.rgba(soft.tint.r, soft.tint.g, soft.tint.b, soft.strength * 0.45) }
                GradientStop { position: 1; color: Qt.rgba(soft.tint.r, soft.tint.g, soft.tint.b, 0) }
            }
            startX: 0
            startY: 0
            PathLine { x: soft.width; y: 0 }
            PathLine { x: soft.width; y: soft.height }
            PathLine { x: 0; y: soft.height }
            PathLine { x: 0; y: 0 }
        }
    }

    // Clear, by day: a warm glow in the top corner, breathing slowly.
    Soft {
        visible: sky.clear && sky.isDay
        width: Math.min(sky.width, 520)
        height: width
        x: sky.width - width * 0.62
        y: -height * 0.5
        tint: "#ffbf73"
        strength: 0.2
        SequentialAnimation on scale {
            running: sky.running && sky.clear && sky.isDay
            loops: Animation.Infinite
            NumberAnimation { from: 1; to: 1.08; duration: 6000; easing.type: Easing.InOutSine }
            NumberAnimation { from: 1.08; to: 1; duration: 6000; easing.type: Easing.InOutSine }
        }
    }

    // Clear, by night: a few stars that twinkle out of step.
    Item {
        anchors.fill: parent
        anchors.margins: 22
        visible: sky.clear && !sky.isDay
        Repeater {
            model: 18
            delegate: Rectangle {
                required property int index
                // Fixed, scattered places (a simple hash of the index), mostly in the upper part.
                x: ((index * 73) % 97) / 97 * parent.width
                y: ((index * 41) % 61) / 61 * parent.height * 0.7
                width: index % 5 === 0 ? 3 : 2
                height: width
                radius: width / 2
                color: "#dfe6ff"
                opacity: 0.4
                SequentialAnimation on opacity {
                    running: sky.running && sky.clear && !sky.isDay
                    loops: Animation.Infinite
                    PauseAnimation { duration: (index * 397) % 2500 }
                    NumberAnimation { to: 0.1; duration: 1800; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 0.5; duration: 1800; easing.type: Easing.InOutSine }
                }
            }
        }
    }

    // Cloud: soft shapes drifting across, fewer when it's only partly cloudy.
    Item {
        anchors.fill: parent
        visible: sky.cloudy && !sky.foggy
        Repeater {
            model: sky.code === 2 ? 3 : 5
            delegate: Soft {
                id: cloud
                required property int index
                width: 300 + (index % 3) * 110
                height: width
                yStretch: 0.42
                y: -height / 2 + 40 + ((index * 53) % 5) * 30
                tint: sky.isDay ? "#cfd8ec" : "#8a94aa"
                strength: 0.09 * sky.heavy + 0.03
                NumberAnimation on x {
                    running: sky.running && sky.cloudy && !sky.foggy
                    loops: Animation.Infinite
                    from: -cloud.width * 0.7 + ((cloud.index * 211) % 300)
                    to: sky.width + ((cloud.index * 211) % 300) - cloud.width * 0.3
                    duration: 60000 + cloud.index * 13000
                }
            }
        }
    }

    // Fog: wide soft bands sliding sideways, in and out of step.
    Item {
        anchors.fill: parent
        visible: sky.foggy
        Repeater {
            model: 4
            delegate: Soft {
                required property int index
                width: sky.width * 1.4
                height: width
                yStretch: 0.12
                y: sky.height * (0.2 + index * 0.2) - height / 2
                tint: "#d3dae8"
                strength: 0.14
                SequentialAnimation on x {
                    running: sky.running && sky.foggy
                    loops: Animation.Infinite
                    NumberAnimation { from: -sky.width * 0.4; to: -sky.width * 0.05; duration: 14000 + index * 3000; easing.type: Easing.InOutSine }
                    NumberAnimation { from: -sky.width * 0.05; to: -sky.width * 0.4; duration: 14000 + index * 3000; easing.type: Easing.InOutSine }
                }
            }
        }
    }

    // Rain: thin slanted streaks falling, out of step.
    Item {
        anchors.fill: parent
        anchors.margins: 22
        clip: true
        visible: sky.rainy
        Repeater {
            model: sky.code === 51 || sky.code === 53 || sky.code === 61 || sky.code === 80 ? 22 : 40
            delegate: Rectangle {
                id: drop
                required property int index
                x: ((index * 89) % 101) / 101 * parent.width
                width: 1.5
                height: 16
                radius: 1
                rotation: 12
                color: "#a9c8ff"
                opacity: 0.22
                NumberAnimation on y {
                    running: sky.running && sky.rainy
                    loops: Animation.Infinite
                    from: -20 - ((drop.index * 37) % 200)
                    to: drop.parent ? drop.parent.height + 20 : 400
                    duration: 900 + (drop.index * 53) % 500
                }
            }
        }
    }

    // Snow: soft flakes drifting down.
    Item {
        anchors.fill: parent
        anchors.margins: 22
        clip: true
        visible: sky.snowy
        Repeater {
            model: 28
            delegate: Rectangle {
                id: flake
                required property int index
                x: ((index * 89) % 101) / 101 * parent.width
                width: index % 3 === 0 ? 4 : 3
                height: width
                radius: width / 2
                color: "#f2f5ff"
                opacity: 0.3
                NumberAnimation on y {
                    running: sky.running && sky.snowy
                    loops: Animation.Infinite
                    from: -10 - ((flake.index * 37) % 200)
                    to: flake.parent ? flake.parent.height + 10 : 400
                    duration: 6000 + (flake.index * 331) % 4000
                }
            }
        }
    }

    // A storm: now and then, the whole sky lights for a moment.
    Rectangle {
        anchors.fill: parent
        anchors.margins: 22
        radius: Theme.radiusMd
        visible: sky.stormy
        color: "#dfe8ff"
        opacity: 0
        SequentialAnimation on opacity {
            running: sky.running && sky.stormy
            loops: Animation.Infinite
            PauseAnimation { duration: 7000 }
            NumberAnimation { to: 0.12; duration: 60 }
            NumberAnimation { to: 0; duration: 160 }
            NumberAnimation { to: 0.08; duration: 60 }
            NumberAnimation { to: 0; duration: 400 }
            PauseAnimation { duration: 5000 }
        }
    }
}
