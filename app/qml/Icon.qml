import QtQuick
import QtQuick.Shapes

// A 24×24 line icon drawn from an SVG path, in the current text colour.
Shape {
    id: icon

    property string path
    property color color: "white"
    property real size: 22

    width: size
    height: size
    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        strokeColor: icon.color
        strokeWidth: 1.6
        fillColor: "transparent"
        capStyle: ShapePath.RoundCap
        joinStyle: ShapePath.RoundJoin
        scale: Qt.size(icon.size / 24, icon.size / 24)
        PathSvg { path: icon.path }
    }
}
