import QtQuick 2.14
import QtQuick.Controls 2.14
import "../shared"

ComboBox {
    id: root
    property bool invalid: false
    property string placeholder

    implicitHeight: Theme.fieldHeight

    contentItem: TextField {
        leftPadding: 8
        rightPadding: 4
        topPadding: 2
        bottomPadding: 2
        text: root.editable ? root.editText : root.displayText
        enabled: root.editable
        readOnly: root.down
        selectByMouse: true
        color: root.enabled ? Theme.text : Theme.dim
        placeholderText: root.placeholder
        verticalAlignment: Text.AlignVCenter
        background: null
    }
    indicator: Icon {
        x: root.width - width - 7
        anchors.verticalCenter: parent.verticalCenter
        size: 14
        symbol: 'chevron-down'
        color: root.enabled ? Theme.dim : Theme.off
    }
    background: Rectangle {
        radius: Theme.radius
        color: root.enabled ? Theme.field : Theme.header
        border.color: root.invalid ? Theme.fault : root.activeFocus || root.down ? Theme.accent : root.hovered ? Theme.off : Theme.border
    }
    delegate: ItemDelegate {
        id: option
        width: root.width - 2
        height: 28
        leftPadding: 8
        highlighted: root.highlightedIndex === index
        contentItem: Label {
            text: modelData
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
            color: root.currentIndex === index ? Theme.accent : Theme.text
        }
        background: Rectangle { color: option.highlighted ? Theme.hover : 'transparent' }
    }
    popup: Popup {
        y: root.height + 2
        width: root.width
        height: Math.min(contentItem.implicitHeight + 2, 262)
        padding: 1
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: root.popup.visible ? root.delegateModel : null
            currentIndex: root.highlightedIndex
            ScrollBar.vertical: ScrollBar {}
        }
        background: Rectangle { radius: Theme.radius; color: Theme.panel; border.color: Theme.off }
    }
}
