import QtQuick 2.14

Rectangle {
    property var control
    color: control.backgroundColor
    border.color: control.borderColor
    border.width: control.borderWidth
    radius: control.borderRadius

    Text {
        anchors.fill: parent
        anchors.margins: 2
        text: control.hasTag ? control.display : control.text
        color: control.color
        font.pixelSize: control.fontSize
        font.bold: control.fontBold
        font.family: control.fontFamily
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
    }
}
