import QtQuick 2.14

//带斜面的工业按钮
Rectangle {
    id: root
    property var control
    readonly property bool down: mouse.pressed
    readonly property color base: control.backgroundColor

    radius: control.borderRadius
    border.color: control.borderColor
    border.width: control.borderWidth
    opacity: control.enabled ? 1 : 0.5
    gradient: Gradient {
        GradientStop { position: 0; color: root.down ? Qt.darker(root.base, 1.5) : Qt.lighter(root.base, 1.25) }
        GradientStop { position: 1; color: root.down ? Qt.darker(root.base, 1.2) : Qt.darker(root.base, 1.25) }
    }

    Text {
        anchors.fill: parent
        anchors.margins: 4
        anchors.topMargin: root.down ? 6 : 4
        text: control.text
        color: control.color
        font.pixelSize: control.fontSize
        font.bold: control.fontBold
        font.family: control.fontFamily
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        enabled: control.runMode
        onClicked: control.click()
        onPressedChanged: control.hold(pressed)
    }
}
