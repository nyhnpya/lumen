import QtQuick
import LumenApp

// The house's own light bleeding through behind everything: four large, slowly drifting pools in
// the colours of the brightest lit bulbs.
Item {
    id: ambient

    property var colors: []   // brightest first

    clip: true

    Repeater {
        model: [[-0.1, -0.15], [0.55, -0.2], [-0.15, 0.55], [0.6, 0.5]]
        delegate: Glow {
            required property var modelData
            required property int index
            readonly property real size: Math.max(ambient.width, ambient.height) * 0.75
            readonly property string pick: ambient.colors[index * 3] || ambient.colors[index] || ""

            width: size
            height: size
            x: modelData[0] * ambient.width + drift.x
            y: modelData[1] * ambient.height + drift.y
            color: pick || "transparent"
            strength: pick ? 0.22 : 0
            Behavior on color { ColorAnimation { duration: 1200 } }

            QtObject {
                id: drift
                property real x: 0
                property real y: 0
            }
            SequentialAnimation {
                running: true
                loops: Animation.Infinite
                ParallelAnimation {
                    NumberAnimation { target: drift; property: "x"; to: size * 0.08; duration: 40000; easing.type: Easing.InOutSine }
                    NumberAnimation { target: drift; property: "y"; to: -size * 0.06; duration: 40000; easing.type: Easing.InOutSine }
                }
                ParallelAnimation {
                    NumberAnimation { target: drift; property: "x"; to: 0; duration: 40000; easing.type: Easing.InOutSine }
                    NumberAnimation { target: drift; property: "y"; to: 0; duration: 40000; easing.type: Easing.InOutSine }
                }
            }
        }
    }
}
