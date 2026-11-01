pragma Singleton
import QtQuick

// Design tokens, mirrored from design/mockup.html.
QtObject {
    readonly property color ink: "#0a0c11"
    readonly property color surface: "#11141b"
    readonly property color raised: "#171b24"
    readonly property color line: Qt.rgba(214 / 255, 222 / 255, 1, 0.08)
    readonly property color lineStrong: Qt.rgba(214 / 255, 222 / 255, 1, 0.16)
    readonly property color text: "#eceef4"
    readonly property color muted: "#8b91a3"
    readonly property color faint: "#5a6072"
    readonly property color accent: "#ffb469"
    readonly property color accentInk: "#2a1806"
    readonly property color ok: "#5fd39a"
    readonly property color warn: "#f2c14e"
    readonly property color crit: "#ff6b6b"
    readonly property color info: "#7ab8ff"

    readonly property real radiusSm: 8
    readonly property real radiusMd: 14
    readonly property real radiusLg: 22
}
