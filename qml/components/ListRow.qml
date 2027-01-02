import QtQuick
import QtQuick.Controls
import "../shared"

//列表行: 图标 + 名称, 悬停时右侧显示操作按钮
Rectangle {
    id: row
    property string iconName
    property string text
    property bool selected: false
    default property alias actions: tools.data
    signal clicked()
    signal doubleClicked()

    implicitHeight: 32
    color: selected ? Theme.selected : hover.hovered ? Theme.hover : 'transparent'

    Rectangle { width: 3; height: parent.height; color: Theme.accent; visible: row.selected }
    MouseArea { anchors.fill: parent; onClicked: row.clicked(); onDoubleClicked: row.doubleClicked() }
    HoverHandler { id: hover }
    Icon {
        id: image
        x: 10
        anchors.verticalCenter: parent.verticalCenter
        visible: row.iconName !== ''
        symbol: row.iconName
        color: row.selected ? Theme.accent : Theme.dim
    }
    Label {
        anchors.left: image.visible ? image.right : parent.left
        anchors.right: tools.left
        anchors.leftMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        text: row.text
        elide: Text.ElideRight
    }
    Row {
        id: tools
        anchors.right: parent.right
        anchors.rightMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        visible: hover.hovered || row.selected
    }
}
