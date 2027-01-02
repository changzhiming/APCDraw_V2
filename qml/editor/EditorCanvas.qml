import QtQuick
import QtQuick.Controls
import "../shared"
import "../components"

//中间画布: 网格背景, 缩放, 滚动
Rectangle {
    id: root
    property var editor
    property real zoom: 1
    readonly property alias host: holder

    function setZoom(z) { zoom = Math.max(0.2, Math.min(4, z)) }

    color: Theme.canvas
    clip: true

    Flickable {
        id: flick
        anchors.fill: parent
        interactive: false
        contentWidth: Math.max(width, (editor.current ? editor.current.width * zoom : 0) + 80)
        contentHeight: Math.max(height, (editor.current ? editor.current.height * zoom : 0) + 80)
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }

        Item {
            id: holder
            x: 40; y: 40
            scale: root.zoom
            transformOrigin: Item.TopLeft

            //工程图纸硬边框和微投影
            Rectangle {
                z: -1
                x: 3; y: 3
                width: editor.current ? editor.current.width : 0
                height: editor.current ? editor.current.height : 0
                visible: !!editor.current
                color: '#7c8899'
                opacity: 0.28
            }
            Rectangle {
                z: -1
                x: -1; y: -1
                width: (editor.current ? editor.current.width : 0) + 2
                height: (editor.current ? editor.current.height : 0) + 2
                visible: !!editor.current
                color: 'transparent'
                border.color: Theme.borderStrong
            }

            Rectangle {
                z: 1000000
                x: editor.band.x; y: editor.band.y
                width: editor.band.width; height: editor.band.height
                visible: width > 0 || height > 0
                color: 'transparent'
                border.color: Theme.accent
            }
        }
    }
    //不能用盖在上面的 MouseArea 处理滚轮: 它会挡掉控件的移动和拉伸光标
    WheelHandler {
        target: null
        acceptedModifiers: Qt.KeyboardModifierMask
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: function(wheel) {
            if(wheel.modifiers & Qt.ControlModifier) {
                root.setZoom(root.zoom * (wheel.angleDelta.y > 0 ? 1.1 : 1 / 1.1))
            } else {
                var dx = wheel.modifiers & Qt.ShiftModifier ? wheel.angleDelta.y : wheel.angleDelta.x
                var dy = wheel.modifiers & Qt.ShiftModifier ? 0 : wheel.angleDelta.y
                flick.contentX = Math.max(0, Math.min(flick.contentWidth - flick.width, flick.contentX - dx / 2))
                flick.contentY = Math.max(0, Math.min(flick.contentHeight - flick.height, flick.contentY - dy / 2))
            }
        }
    }
    Column {
        anchors.centerIn: parent
        visible: !editor.current
        spacing: 12
        Icon { anchors.horizontalCenter: parent.horizontalCenter; symbol: Project.isOpen ? 'window' : 'project'; size: 64; color: Theme.off }
        Label {
            color: Theme.dim
            font.pixelSize: 16
            text: Project.isOpen ? '在左侧"窗口"面板点击 + 新建窗口' : '新建或打开一个工程 (Ctrl+N / Ctrl+O)'
        }
    }
}
