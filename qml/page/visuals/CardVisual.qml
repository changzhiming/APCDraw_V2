import QtQuick 2.14
import "../../shared"

//数值卡: 名称, 大号数值和单位
Rectangle {
    id: root
    property var control
    readonly property color accent: control.bad ? Theme.warn : control.ruleColor || control.fillColor

    color: control.backgroundColor
    border.color: control.borderColor
    border.width: control.borderWidth
    radius: control.borderRadius

    Rectangle { x: 1; y: 1; width: 5; height: parent.height - 2; color: root.accent }
    Text {
        id: caption
        x: 14; y: 6
        width: parent.width - 20
        text: control.text
        color: control.color
        font.pixelSize: control.fontSize
        font.bold: control.fontBold
        font.family: control.fontFamily
        elide: Text.ElideRight
    }
    Text {
        anchors.top: caption.bottom
        anchors.bottom: parent.bottom
        x: 14
        width: parent.width - 20
        text: control.runMode ? control.display : '123.4'
        color: root.accent
        font.pixelSize: control.fontSize * 2
        font.bold: true
        fontSizeMode: Text.Fit
        minimumPixelSize: 8
        verticalAlignment: Text.AlignVCenter
    }
}
