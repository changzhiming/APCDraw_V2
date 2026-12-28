import QtQuick 2.14
import App.Native 1.0
import "../../shared"
import "../../components"

Item {
    id: root
    property var control
    //还没有选择图片时显示占位框
    readonly property bool empty: control.imageSource === ''

    Rectangle {
        anchors.fill: parent
        visible: root.empty
        color: Theme.field
        border.color: Theme.border
        Icon { anchors.centerIn: parent; symbol: 'image'; size: Math.max(12, Math.min(48, Math.min(parent.width, parent.height) / 2)); color: Theme.off }
    }
    Image {
        anchors.fill: parent
        visible: !root.empty
        source: root.empty ? '' : Store.imageUrl(control.imageSource)
        sourceSize.width: width
        sourceSize.height: height
    }
}
