import QtQuick 2.14
import "../../shared"

//按变量值显示文字和底色, 例如 停止/运行/故障
Rectangle {
    property var control
    color: control.bad ? Theme.warn : control.backgroundColor
    border.color: control.borderColor
    border.width: control.borderWidth
    radius: control.borderRadius

    Text {
        anchors.fill: parent
        anchors.margins: 2
        text: control.bad ? '无效' : control.rule && control.rule.text || control.text
        color: control.color
        font.pixelSize: control.fontSize
        font.bold: control.fontBold
        font.family: control.fontFamily
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
    }
}
