import QtQuick
import "../../shared"

Rectangle {
    id: root
    property var control
    color: '#eef2f7'
    border.color: control.bad ? Theme.warn : '#94a3b8'
    radius: Theme.radius

    Rectangle {
        x: 2; y: 2
        width: (root.width - 4) * root.control.ratio
        height: root.height - 4
        radius: Theme.radius
        color: root.control.ruleColor || root.control.fillColor
    }
    Text {
        anchors.centerIn: parent
        text: root.control.runMode && !root.control.ownText ? root.control.display : root.control.caption
        color: root.control.color
        font.pixelSize: Math.max(10, Math.min(16, root.height - 8))
    }
}
