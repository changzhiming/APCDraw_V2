import QtQuick

Rectangle {
    property var control
    color: control.backgroundColor
    border.color: control.borderColor
    border.width: control.borderWidth
    radius: control.borderRadius

    Text {
        anchors.fill: parent
        anchors.margins: 2
        text: control.hasTag && !control.ownText ? control.display : control.caption
        color: control.color
        font.pixelSize: control.fontSize
        font.bold: control.fontBold
        font.family: control.fontFamily
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
    }
}
