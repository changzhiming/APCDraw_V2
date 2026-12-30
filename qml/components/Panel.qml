import QtQuick 2.14
import QtQuick.Controls 2.14
import "../shared"

//带标题栏的面板
Rectangle {
    id: panel
    property string title
    property string iconName
    property alias tools: toolRow.data
    default property alias content: body.data

    color: Theme.panel
    border.color: Theme.border

    Rectangle {
        id: bar
        width: parent.width
        height: 34
        color: Theme.header
        Rectangle { width: 3; height: parent.height; color: Theme.accent }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
        Icon { id: image; x: 11; anchors.verticalCenter: parent.verticalCenter; symbol: panel.iconName; color: Theme.accent; size: 15 }
        Label { anchors.left: image.right; anchors.leftMargin: 8; anchors.verticalCenter: parent.verticalCenter; text: panel.title; font.bold: true }
        Row { id: toolRow; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; anchors.rightMargin: 3 }
    }
    Item {
        id: body
        anchors.fill: parent
        anchors.topMargin: bar.height
        anchors.margins: 1
        clip: true
    }
}
