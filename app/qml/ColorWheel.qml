import QtQuick
import LumenApp

// Hue around the rim, saturation from the white centre outwards. Reports `preview(hue, saturation)`
// while dragged (at most every previewThrottleMs) and `commit(hue, saturation)` on release.
Item {
    id: wheel

    property real hue: 0          // degrees, shown when not dragging
    property real saturation: 0
    property color dotColor: "white"

    signal preview(real hue, real saturation)
    signal commit(real hue, real saturation)

    implicitWidth: 240
    implicitHeight: 240

    property real dragHue: hue
    property real dragSaturation: saturation
    readonly property real shownHue: area.pressed ? dragHue : hue
    readonly property real shownSaturation: area.pressed ? dragSaturation : saturation

    Canvas {
        id: canvas
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        onPaint: {
            const ctx = getContext("2d"), r = width / 2
            ctx.reset()
            for (let a = 0; a < 360; a++) {
                ctx.beginPath()
                ctx.moveTo(r, r)
                ctx.arc(r, r, r, (a - 90.6) * Math.PI / 180, (a - 89.4) * Math.PI / 180)
                ctx.fillStyle = Qt.hsla(a / 360, 1, 0.5, 1)
                ctx.fill()
            }
            const g = ctx.createRadialGradient(r, r, 0, r, r, r)
            g.addColorStop(0, "rgba(255,255,255,1)")
            g.addColorStop(1, "rgba(255,255,255,0)")
            ctx.fillStyle = g
            ctx.beginPath()
            ctx.arc(r, r, r, 0, Math.PI * 2)
            ctx.fill()
        }
    }

    Rectangle {
        readonly property real angle: (wheel.shownHue - 90) * Math.PI / 180
        readonly property real dist: wheel.shownSaturation * wheel.width / 2
        x: wheel.width / 2 + Math.cos(angle) * dist - width / 2
        y: wheel.height / 2 + Math.sin(angle) * dist - height / 2
        width: 22
        height: 22
        radius: 11
        color: wheel.dotColor
        border.color: "white"
        border.width: 3
    }

    MouseArea {
        id: area
        anchors.fill: parent
        cursorShape: Qt.CrossCursor
        property real lastSent: 0

        function pick(mouse) {
            const x = mouse.x - wheel.width / 2, y = mouse.y - wheel.height / 2
            wheel.dragHue = ((Math.atan2(y, x) * 180 / Math.PI + 90) + 360) % 360
            wheel.dragSaturation = Math.min(1, Math.hypot(x, y) / (wheel.width / 2))
        }
        onPressed: mouse => { pick(mouse); wheel.preview(wheel.dragHue, wheel.dragSaturation); lastSent = Date.now() }
        onPositionChanged: mouse => {
            pick(mouse)
            if (Date.now() - lastSent >= App.config.value("previewThrottleMs")) {
                lastSent = Date.now()
                wheel.preview(wheel.dragHue, wheel.dragSaturation)
            }
        }
        onReleased: wheel.commit(wheel.dragHue, wheel.dragSaturation)
    }
}
