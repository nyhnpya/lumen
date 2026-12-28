import QtQuick
import LumenApp

// The screen saver: the Lumen logo, the time and date, and the weather at home, on black. Main
// shows it when Home has sat untouched for a while (Settings → Screen → Screen saver after) and
// wakes it with any touch, click or key; later a presence sensor can wake it too (Main.wake()).
// It takes the touch that wakes it, so nothing on Home underneath is pressed by it.
Item {
    id: saver

    property bool shown: false
    signal touched()

    readonly property var areas: App.hub.weather || []
    readonly property var home: areas.find(a => a.isHome) || (areas.length > 0 ? areas[0] : null)
    readonly property var sky: home ? WeatherWords.describe(home.code, home.isDay) : null
    readonly property var today: home && home.days && home.days.length > 0 ? home.days[0] : null
    function deg(v) { return Math.round(v) + "°" }

    visible: opacity > 0
    opacity: shown ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: 600; easing.type: Easing.InOutQuad } }

    Rectangle {
        anchors.fill: parent
        color: "black"
    }

    // Every touch, click and scroll: wakes it, and goes no further.
    MouseArea {
        anchors.fill: parent
        hoverEnabled: false
        onPressed: saver.touched()
        onWheel: wheel => saver.touched()
    }

    // The content drifts a little each minute, so nothing sits on the same pixels for hours.
    property real driftX: 0
    property real driftY: 0
    Connections {
        target: Clock
        function onNowChanged() {
            if (saver.shown) {
                saver.driftX = (Math.random() - 0.5) * Math.min(160, saver.width * 0.2)
                saver.driftY = (Math.random() - 0.5) * Math.min(200, saver.height * 0.2)
            }
        }
    }
    Behavior on driftX { NumberAnimation { duration: 4000; easing.type: Easing.InOutSine } }
    Behavior on driftY { NumberAnimation { duration: 4000; easing.type: Easing.InOutSine } }

    readonly property real unit: Math.min(width, height)

    Column {
        anchors.centerIn: parent
        anchors.horizontalCenterOffset: saver.driftX
        anchors.verticalCenterOffset: saver.driftY
        spacing: saver.unit * 0.05

        // The logo: the app's icon, with its name.
        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: saver.unit * 0.015
            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                source: "qrc:/lumen/lumen.png"
                width: saver.unit * 0.16
                height: width
                sourceSize.width: 512
                sourceSize.height: 512
                smooth: true
                mipmap: true
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Lumen"
                color: Theme.muted
                font.family: Theme.fontDisplay
                font.pixelSize: Math.max(18, saver.unit * 0.04)
                font.weight: Font.Medium
                font.letterSpacing: 2
            }
        }

        // The time and date.
        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 0
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: saver.unit * 0.015
                Text {
                    id: timeText
                    text: Clock.time
                    color: Theme.text
                    font.family: Theme.fontDisplay
                    font.pixelSize: Math.max(48, saver.unit * 0.2)
                    font.weight: Font.Light
                    font.features: { "tnum": 1 }
                }
                Text {
                    visible: Clock.meridiem !== ""
                    anchors.baseline: timeText.baseline
                    text: Clock.meridiem
                    color: Theme.muted
                    font.family: Theme.fontDisplay
                    font.pixelSize: Math.max(18, saver.unit * 0.05)
                }
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: Clock.date
                color: Theme.muted
                font.family: Theme.fontBody
                font.pixelSize: Math.max(16, saver.unit * 0.04)
            }
        }

        // The weather at home, when the hub has it.
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: saver.home !== null && saver.home.error === ""
            spacing: saver.unit * 0.03
            Icon {
                anchors.verticalCenter: parent.verticalCenter
                size: Math.max(36, saver.unit * 0.09)
                path: saver.sky ? saver.sky.icon : ""
                color: Theme.text
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: saver.home ? saver.deg(saver.home.temperature) : ""
                color: Theme.text
                font.family: Theme.fontDisplay
                font.pixelSize: Math.max(32, saver.unit * 0.08)
                font.weight: Font.DemiBold
                font.features: { "tnum": 1 }
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                Text {
                    text: saver.sky ? saver.sky.text : ""
                    color: Theme.text
                    font.family: Theme.fontBody
                    font.pixelSize: Math.max(15, saver.unit * 0.032)
                }
                Text {
                    visible: saver.today !== null
                    text: saver.today ? "H " + saver.deg(saver.today.high) + "  L " + saver.deg(saver.today.low) : ""
                    color: Theme.muted
                    font.family: Theme.fontBody
                    font.pixelSize: Math.max(14, saver.unit * 0.028)
                    font.features: { "tnum": 1 }
                }
            }
        }
    }
}
