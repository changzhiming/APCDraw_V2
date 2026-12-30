import QtQuick 2.14
import QtQuick.Controls 2.14
import "../shared"

//带图标的按钮; primary 为主要操作
Button {
    id: root
    property string iconName
    property bool primary: false
    readonly property color foreground: !enabled ? Theme.off : primary ? '#ffffff' : Theme.icon

    implicitHeight: Theme.fieldHeight
    implicitWidth: Math.max(text ? 72 : 30, contentItem.implicitWidth + 20)
    padding: 0
    spacing: 6
    icon.source: iconName ? 'qrc:/icons/' + iconName + '.svg' : ''
    icon.color: foreground
    icon.width: 16
    icon.height: 16
    palette.buttonText: foreground
    background: Rectangle {
        radius: Theme.radius
        color: root.primary ? (root.down ? Qt.darker(Theme.accent, 1.2) : root.hovered ? Qt.lighter(Theme.accent, 1.1) : Theme.accent)
                            : root.down ? Theme.selected : root.hovered ? Theme.hover : Theme.field
        border.color: root.primary ? Qt.darker(Theme.accent, 1.25) : root.activeFocus || root.hovered ? Theme.borderStrong : Theme.border
    }
}
