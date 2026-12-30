import QtQuick 2.14
import QtQuick.Controls 2.14
import "../shared"
import "../components"

//窗口边缘的竖排标签: 点击弹出对应面板, 再点一次收起
Rectangle {
    id: root
    property var tabs: []           //[{key, title, icon}]
    property string current         //空串表示全部收起
    property bool onRight: false
    signal picked(string key)

    width: 32
    color: Theme.chrome

    Rectangle { x: root.onRight ? 0 : parent.width - 1; width: 1; height: parent.height; color: Theme.border }
    Column {
        width: parent.width
        spacing: 2
        topPadding: 4
        Repeater {
            model: root.tabs
            Rectangle {
                id: tab
                readonly property bool active: root.current === modelData.key
                objectName: 'tab-' + modelData.key
                width: parent.width
                height: content.height + 18
                color: active ? Theme.panel : mouse.containsMouse ? Theme.hover : 'transparent'

                Rectangle { x: root.onRight ? parent.width - 3 : 0; width: 3; height: parent.height; color: Theme.accent; visible: tab.active }
                Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: Theme.border; visible: tab.active }
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border; visible: tab.active }
                Column {
                    id: content
                    anchors.centerIn: parent
                    spacing: 3
                    Icon { anchors.horizontalCenter: parent.horizontalCenter; size: 16; symbol: modelData.icon; color: tab.active ? Theme.accent : Theme.icon }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        horizontalAlignment: Text.AlignHCenter
                        text: modelData.title.split('').join('\n')
                        font.pixelSize: Theme.smallSize
                        color: tab.active ? Theme.accent : Theme.text
                    }
                }
                MouseArea {
                    id: mouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: root.picked(tab.active ? '' : modelData.key)
                }
            }
        }
    }
}
