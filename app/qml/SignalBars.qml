import QtQuick
import LumenApp

// Wi-Fi strength as four bars and dBm: green from −65, amber to −75, red below.
Row {
    id: bars

    property int rssi: 0
    readonly property int level: rssi === 0 ? 0 : rssi > -55 ? 4 : rssi > -65 ? 3 : rssi > -75 ? 2 : 1
    readonly property color tone: level >= 3 ? Theme.ok : level === 2 ? Theme.warn : Theme.crit

    spacing: 6

    Row {
        anchors.bottom: label.baseline
        spacing: 2
        Repeater {
            model: [4, 7, 10, 12]
            delegate: Rectangle {
                required property int modelData
                required property int index
                anchors.bottom: parent.bottom
                width: 3
                height: modelData
                radius: 1
                color: index < bars.level ? bars.tone : Theme.faint
            }
        }
    }
    Text {
        id: label
        text: bars.rssi ? bars.rssi + " dBm" : "—"
        color: Theme.text
        font.family: Theme.fontBody
        font.pixelSize: Theme.sizeSmall
        font.features: { "tnum": 1 }
    }
}
