import QtQuick
import QtQuick.Shapes
import LumenApp

// A bulb seen head-on: a lit sphere in the light's colour with a halo, or dark glass when off.
Item {
    id: orb

    property color color: Theme.accent
    property bool lit: true
    property real brightness: 1   // halo strength

    implicitWidth: 38
    implicitHeight: 38

    Glow {
        anchors.centerIn: parent
        width: parent.width * 2.6
        height: width
        color: orb.color
        strength: orb.lit ? 0.35 + 0.5 * orb.brightness : 0
    }

    Shape {
        anchors.fill: parent
        // Default renderer with multisampling for a smooth edge: Qt 6.7's CurveRenderer crashes on the
        // render thread when shapes change.
        layer.enabled: true
        layer.samples: 4

        ShapePath {
            strokeWidth: -1
            fillGradient: RadialGradient {
                centerX: orb.width * 0.38; centerY: orb.height * 0.32
                focalX: centerX; focalY: centerY
                centerRadius: orb.width * 0.75
                GradientStop { position: 0; color: orb.lit ? Qt.rgba(1, 1, 1, 0.95) : "#3a3f4c" }
                GradientStop { position: 0.42; color: orb.lit ? orb.color : "#262a34" }
                GradientStop { position: 1; color: orb.lit ? Theme.shade(orb.color, 0.55) : "#1d2029" }
            }
            PathAngleArc {
                centerX: orb.width / 2; centerY: orb.height / 2
                radiusX: orb.width / 2; radiusY: orb.height / 2
                startAngle: 0; sweepAngle: 360
            }
        }
    }
}
