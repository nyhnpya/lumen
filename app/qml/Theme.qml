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

    // Section and system icons: 24×24 line paths for Icon.
    readonly property var icons: ({
        home: "M3 11l9-7 9 7v9a1 1 0 0 1-1 1h-5v-6H9v6H4a1 1 0 0 1-1-1z",
        lights: "M9 18h6M10 21h4M12 3a6 6 0 0 0-4 10.5c.8.8 1 1.5 1 2.5h6c0-1 .2-1.7 1-2.5A6 6 0 0 0 12 3z",
        climate: "M10 14.5V5a2 2 0 1 1 4 0v9.5a4 4 0 1 1-4 0zM12 17.5v-6",
        media: "M4 5h16a1 1 0 0 1 1 1v10a1 1 0 0 1-1 1H4a1 1 0 0 1-1-1V6a1 1 0 0 1 1-1zM8 21h8M12 17v4",
        energy: "M13 3L5 14h6l-1 7 8-11h-6z",
        more: "M4 4h6v6H4zM14 4h6v6h-6zM4 14h6v6H4zM14 14h6v6h-6z",
        scenes: "M12 9a4 4 0 1 0-8 0a4 4 0 1 0 8 0M20 9a4 4 0 1 0-8 0a4 4 0 1 0 8 0M16 15a4 4 0 1 0-8 0a4 4 0 1 0 8 0",
        automations: "M12 7v5l3 2M21 12a9 9 0 1 1-18 0a9 9 0 0 1 18 0",
        workbench: "M4 17l5-5-5-5M12 19h8",
        audit: "M12 3l8 4v5c0 5-3.5 8-8 9-4.5-1-8-4-8-9V7zM9 12l2 2 4-4",
        computers: "M4 5h16a1 1 0 0 1 1 1v9a1 1 0 0 1-1 1H4a1 1 0 0 1-1-1V6a1 1 0 0 1 1-1zM2 19h20",
        settings: "M4 7h9M17 7h3M15 5v4M4 12h3M11 12h9M9 10v4M4 17h11M19 17h1M17 15v4",
        back: "M15 5l-7 7 7 7",
        chevron: "M9 5l7 7-7 7"
    })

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
