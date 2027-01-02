import QtQuick
import App.Native 1.0
import "../shared"

//无边框窗口的外框和四边/四角缩放
Item {
    id: root
    property var window
    readonly property int grip: 5

    Rectangle { anchors.fill: parent; color: 'transparent'; border.color: Theme.borderStrong }

    Repeater {
        model: [Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge, Qt.BottomEdge,
                Qt.LeftEdge | Qt.TopEdge, Qt.RightEdge | Qt.TopEdge, Qt.LeftEdge | Qt.BottomEdge, Qt.RightEdge | Qt.BottomEdge]
        MouseArea {
            readonly property int edges: modelData
            readonly property bool atLeft: edges & Qt.LeftEdge
            readonly property bool atRight: edges & Qt.RightEdge
            readonly property bool atTop: edges & Qt.TopEdge
            readonly property bool atBottom: edges & Qt.BottomEdge
            readonly property bool corner: (atLeft || atRight) && (atTop || atBottom)
            property point from
            property rect start
            property bool systemResizing: false

            x: atRight ? root.width - width : 0
            y: atBottom ? root.height - height : 0
            width: corner ? root.grip * 2 : atLeft || atRight ? root.grip : root.width
            height: corner ? root.grip * 2 : atTop || atBottom ? root.grip : root.height
            z: corner ? 1 : 0
            cursorShape: !corner ? (atLeft || atRight ? Qt.SizeHorCursor : Qt.SizeVerCursor)
                       : (atLeft && atTop) || (atRight && atBottom) ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
            onPressed: {
                systemResizing = typeof root.window.startSystemResize === 'function' && root.window.startSystemResize(edges)
                if(systemResizing) return
                from = System.cursorPos()
                start = Qt.rect(root.window.x, root.window.y, root.window.width, root.window.height)
            }
            onReleased: systemResizing = false
            onPositionChanged: {
                if(!pressed || systemResizing) return
                var now = System.cursorPos(), dx = now.x - from.x, dy = now.y - from.y
                var w = Math.max(root.window.minimumWidth, start.width + (atLeft ? -dx : atRight ? dx : 0))
                var h = Math.max(root.window.minimumHeight, start.height + (atTop ? -dy : atBottom ? dy : 0))
                root.window.x = atLeft ? start.x + start.width - w : start.x
                root.window.y = atTop ? start.y + start.height - h : start.y
                root.window.width = w
                root.window.height = h
            }
        }
    }
}
