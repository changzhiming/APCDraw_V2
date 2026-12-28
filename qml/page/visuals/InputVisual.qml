import QtQuick 2.14
import QtQuick.Controls 2.14

TextField {
    id: field
    property var control
    readonly property string shown: control.hasTag ? (control.value === undefined ? '' : String(control.value)) : control.text

    function refresh() { if(!activeFocus) text = shown }
    onShownChanged: refresh()
    onActiveFocusChanged: refresh()
    Component.onCompleted: text = shown

    readOnly: !control.runMode
    activeFocusOnTab: control.runMode
    selectByMouse: true
    placeholderText: '输入'
    color: control.color
    font.pixelSize: control.fontSize
    font.bold: control.fontBold
    font.family: control.fontFamily
    verticalAlignment: TextInput.AlignVCenter
    horizontalAlignment: TextInput.AlignHCenter

    background: Rectangle {
        color: control.backgroundColor
        border.color: field.activeFocus ? '#1769c4' : control.borderColor
        border.width: control.borderWidth
        radius: control.borderRadius
    }

    property bool accepting: false
    onAccepted: {
        accepting = true
        control.submit(text, true)
        focus = false
        accepting = false
    }
    onEditingFinished: if(!accepting) control.submit(text, false)
}
