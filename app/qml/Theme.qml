pragma Singleton
import QtQuick

// Design tokens, mirrored from design/mockup.html. Single dark look by design: the UI is lit by
// the house's own lights.
QtObject {
    readonly property color ink: "#0a0c11"
    readonly property color surface: "#11141b"
    readonly property color raised: "#171b24"
    readonly property color line: Qt.rgba(214 / 255, 222 / 255, 1, 0.08)
    readonly property color lineStrong: Qt.rgba(214 / 255, 222 / 255, 1, 0.16)
    readonly property color lineHover: Qt.rgba(214 / 255, 222 / 255, 1, 0.3)
    readonly property color text: "#eceef4"
    readonly property color muted: "#8b91a3"
    readonly property color faint: "#5a6072"
    readonly property color accent: "#ffb469"      // incandescent amber, the colour of a 2700K bulb
    readonly property color accentInk: "#2a1806"
    readonly property color accentWash: Qt.rgba(1, 0.706, 0.412, 0.1)
    readonly property color ok: "#5fd39a"
    readonly property color warn: "#f2c14e"
    readonly property color crit: "#ff6b6b"
    readonly property color info: "#7ab8ff"
    readonly property color unlit: "#2a2e38"         // a bulb that's off

    // Bundled in app/fonts (OFL); main.cpp registers them. Fallbacks match the mockup.
    readonly property string fontDisplay: "Bricolage Grotesque"
    readonly property string fontBody: "Figtree"
    readonly property string fontMono: "JetBrains Mono"

    readonly property real radiusSm: 8
    readonly property real radiusMd: 14
    readonly property real radiusLg: 22

    readonly property int gutter: 32
    readonly property int gutterNarrow: 16
    readonly property int narrowWidth: 720       // below this: bottom bar, two-column tiles

    // Type scale.
    readonly property int sizeH1: 44
    readonly property int sizeH2: 21
    readonly property int sizeBody: 15
    readonly property int sizeSmall: 13
    readonly property int sizeMeta: 12
    readonly property int sizeEyebrow: 12

    function alpha(c, a) { return Qt.rgba(c.r, c.g, c.b, a) }
    function shade(c, f) { return Qt.rgba(c.r * f, c.g * f, c.b * f, c.a) }
}
