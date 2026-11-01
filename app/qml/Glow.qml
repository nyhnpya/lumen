import QtQuick
import QtQuick.Shapes

// A soft pool of light: a circle that fades from `color` at the centre to nothing at the edge.
Shape {
    id: glow

    property color color: "transparent"
    property real strength: 1     // centre opacity

    // Default renderer: Qt 6.7's CurveRenderer crashes on the render thread when shapes change, and
    // a soft gradient needs no curve-accurate edge anyway.
    opacity: strength
    Behavior on opacity { NumberAnimation { duration: 600 } }

    ShapePath {
        strokeWidth: -1
        fillGradient: RadialGradient {
            centerX: glow.width / 2; centerY: glow.height / 2
            focalX: centerX; focalY: centerY
            centerRadius: Math.min(glow.width, glow.height) / 2
            GradientStop { position: 0; color: glow.color }
            GradientStop { position: 0.45; color: Qt.rgba(glow.color.r, glow.color.g, glow.color.b, glow.color.a * 0.35) }
            GradientStop { position: 1; color: "transparent" }
        }
        PathAngleArc {
            centerX: glow.width / 2; centerY: glow.height / 2
            radiusX: glow.width / 2; radiusY: glow.height / 2
            startAngle: 0; sweepAngle: 360
        }
    }
}
