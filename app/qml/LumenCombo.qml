import QtQuick
import QtQuick.Controls
import LumenApp

// Pill drop-down in the theme. Use `textRole` / `valueRole` for object models.
ComboBox {
    id: control

    implicitHeight: 34
    leftPadding: 14
    rightPadding: 30
    font.family: Theme.fontBody
    font.pixelSize: Theme.sizeSmall
    focusPolicy: Qt.StrongFocus

    // Where it should stand, for a model that's a JS array rebuilt on every change (the hub's
    // devices, many times a second while one pairs): bind this instead of currentIndex. A new model
    // puts a ComboBox back on its first entry without its currentIndex binding noticing; this puts
    // it back. -2: not used (currentIndex is the caller's).
    property int shown: -2
    onShownChanged: if (shown !== -2) currentIndex = shown
    onModelChanged: if (shown !== -2) currentIndex = shown
    onCountChanged: if (shown !== -2) currentIndex = shown
    Component.onCompleted: if (shown !== -2) currentIndex = shown

    background: Rectangle {
        radius: height / 2
        color: Theme.raised
        border.color: control.activeFocus ? Theme.accent : control.hovered ? Theme.lineHover : Theme.lineStrong
    }
    contentItem: Text {
        text: control.displayText
        font: control.font
        color: Theme.text
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: Text {
        x: control.width - width - 12
        anchors.verticalCenter: parent.verticalCenter
        text: "▾"
        color: Theme.muted
        font.pixelSize: 12
    }
    delegate: ItemDelegate {
        id: option
        required property var model
        required property var modelData
        required property int index
        width: ListView.view ? ListView.view.width : 0
        highlighted: control.highlightedIndex === index
        contentItem: Text {
            // JS arrays give each entry as modelData; item models give roles on `model`.
            text: !control.textRole ? option.modelData
                : Array.isArray(control.model) ? option.modelData[control.textRole] : option.model[control.textRole]
            color: Theme.text
            font: control.font
            elide: Text.ElideRight
        }
        background: Rectangle { color: parent.highlighted ? Theme.line : "transparent"; radius: Theme.radiusSm }
    }
    popup: Popup {
        y: control.height + 4
        width: Math.max(control.width, 220)
        implicitHeight: Math.min(contentItem.implicitHeight + 12, 320)
        padding: 6
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator {}
        }
        background: Rectangle {
            radius: Theme.radiusMd
            color: Theme.raised
            border.color: Theme.lineStrong
        }
    }
}
