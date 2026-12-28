import QtQuick 2.14
import QtQuick.Controls 2.14
import "../shared"

TextField {
    id: root
    implicitHeight: Theme.fieldHeight
    topPadding: 2
    bottomPadding: 2
    leftPadding: 8
    selectByMouse: true
    verticalAlignment: TextInput.AlignVCenter
    color: enabled ? Theme.text : Theme.dim
    property string suffix          //单位等, 显示在右侧
    property bool invalid: false
    rightPadding: suffix ? unit.implicitWidth + 12 : 8

    background: Rectangle {
        radius: Theme.radius
        color: root.enabled ? Theme.field : Theme.header
        border.color: root.invalid ? Theme.fault : root.activeFocus ? Theme.accent : root.hovered ? Theme.off : Theme.border
    }
    Label {
        id: unit
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        text: root.suffix
        color: Theme.dim
        font.pixelSize: 11
    }
}
