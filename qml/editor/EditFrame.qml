import QtQuick
import "../shared"

//编辑状态下盖在控件上: 选择, 拖动, 八点缩放
Item {
    id: frame
    property var control
    property var editor

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        hoverEnabled: true
        cursorShape: Qt.SizeAllCursor
        property point start
        property bool dragging: false

        onPressed: function(mouse) {
            editor.forceActiveFocus()
            if(mouse.button === Qt.LeftButton && (mouse.modifiers & Qt.ControlModifier)) editor.toggle(control)
            else if(!control.selected) editor.setSelection([control])
            if(mouse.button === Qt.RightButton) {
                editor.contextMenuRequested()
                return
            }
            start = mapToItem(control.parent, mouse.x, mouse.y)
            dragging = false
            editor.beginDrag()
        }
        onPositionChanged: function(mouse) {
            if(!(pressedButtons & Qt.LeftButton) || !control.selected) return
            var p = mapToItem(control.parent, mouse.x, mouse.y)
            var dx = p.x - start.x, dy = p.y - start.y
            if(!dragging && Math.abs(dx) < 4 && Math.abs(dy) < 4) return
            dragging = true
            editor.drag(dx, dy)
        }
        onReleased: if(dragging) editor.changed()

        Rectangle {
            anchors.fill: parent
            color: 'transparent'
            border.color: control.selected ? Theme.accent : parent.containsMouse ? Theme.dim : 'transparent'
            border.width: control.selected ? 2 : 1
        }
    }

    //四条边和四个角都能拉伸; 手柄和判定区按屏幕像素, 不随画布缩放变小
    readonly property bool resizable: control.selected && editor.selection.length === 1
    readonly property real zoom: control.page && control.page.parent ? control.page.parent.scale : 1
    Repeater {
        //[水平, 垂直]: 0 左/上, 1 右/下, 0.5 不变; 前四个是整条边, 后四个是角, 最后四个只画边中点
        model: frame.resizable ? [[0, 0.5], [1, 0.5], [0.5, 0], [0.5, 1], [0, 0], [1, 0], [0, 1], [1, 1]] : []
        Item {
            id: handle
            readonly property real hx: modelData[0]
            readonly property real hy: modelData[1]
            readonly property real grip: Math.min(12 / frame.zoom, Math.min(frame.width, frame.height) * 0.6)
            readonly property bool corner: hx !== 0.5 && hy !== 0.5
            x: frame.width * hx - width / 2
            y: frame.height * hy - height / 2
            width: hx === 0.5 ? Math.max(0, frame.width - grip) : grip
            height: hy === 0.5 ? Math.max(0, frame.height - grip) : grip

            Rectangle {
                anchors.centerIn: parent
                width: 8 / frame.zoom; height: width
                color: '#ffffff'
                border.color: Theme.accent
                border.width: 1.5 / frame.zoom
            }

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: handle.hx === 0.5 ? Qt.SizeVerCursor : handle.hy === 0.5 ? Qt.SizeHorCursor
                           : handle.hx === handle.hy ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
                property point start
                property rect origin
                preventStealing: true
                onPressed: function(mouse) {
                    start = mapToItem(control.parent, mouse.x, mouse.y)
                    origin = Qt.rect(control.x, control.y, control.width, control.height)
                }
                onPositionChanged: function(mouse) {
                    if(!pressed) return
                    var p = mapToItem(control.parent, mouse.x, mouse.y)
                    var dx = p.x - start.x, dy = p.y - start.y
                    if(handle.hx === 1) control.width = Math.max(10, editor.snapped(origin.width + dx))
                    if(handle.hy === 1) control.height = Math.max(10, editor.snapped(origin.height + dy))
                    if(handle.hx === 0) {
                        var x = Math.min(editor.snapped(origin.x + dx), origin.x + origin.width - 10)
                        control.width = origin.x + origin.width - x
                        control.x = x
                    }
                    if(handle.hy === 0) {
                        var y = Math.min(editor.snapped(origin.y + dy), origin.y + origin.height - 10)
                        control.height = origin.y + origin.height - y
                        control.y = y
                    }
                }
                onReleased: editor.changed()
            }
        }
    }
}
