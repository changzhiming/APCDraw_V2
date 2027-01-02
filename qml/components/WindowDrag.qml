import QtQuick
import QtQuick.Window
import App.Native 1.0

//标题栏的空白处: 拖动窗口, 双击最大化
MouseArea {
    id: root
    property var window
    property point from         //按下时的鼠标和窗口位置
    property point origin
    property bool moving: false

    function toggle() {
        if(window.visibility === Window.Maximized) window.showNormal()
        else window.showMaximized()
    }
    onPressed: {
        from = System.cursorPos()
        origin = Qt.point(window.x, window.y)
        moving = true
    }
    onReleased: moving = false
    onDoubleClicked: { moving = false; toggle() }
    onPositionChanged: function(mouse) {
        if(!moving) return
        var now = System.cursorPos()
        if(Math.abs(now.x - from.x) + Math.abs(now.y - from.y) < 4) return
        //系统接管拖动 (Qt 5.15+ / Qt 6), 返回 false (如 offscreen) 时回退到手动移动
        if(typeof window.startSystemMove === 'function' && window.startSystemMove()) {
            moving = false
            return
        }
        if(window.visibility === Window.Maximized) {
            //先还原, 鼠标在标题栏上的相对位置不变
            var ratio = mouse.x / width, top = mouse.y
            window.showNormal()
            origin = Qt.point(now.x - window.width * ratio, now.y - top)
            from = now
        }
        window.x = origin.x + now.x - from.x
        window.y = origin.y + now.y - from.y
    }
}
