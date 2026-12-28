import QtQuick 2.14

Rectangle {
    id: root
    property var control
    property date now: new Date()
    color: control.backgroundColor
    border.color: control.borderColor
    border.width: control.borderWidth
    radius: control.borderRadius

    Timer { interval: 500; repeat: true; running: root.visible && (!root.control.runMode || root.control.live); triggeredOnStart: true; onTriggered: root.now = new Date() }
    Text {
        anchors.fill: parent
        text: Qt.formatDateTime(root.now, root.control.timeFormat)
        color: root.control.color
        font.pixelSize: root.control.fontSize
        font.bold: root.control.fontBold
        font.family: root.control.fontFamily
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignHCenter
    }
}
