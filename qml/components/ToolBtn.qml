import QtQuick 2.14
import QtQuick.Controls 2.14
import "../shared"

ToolButton {
    id: root
    property string tip
    property string iconName
    property bool dark: false        //运行态深色顶栏
    property color tint: dark ? Theme.runBarText : Theme.icon
    readonly property color foreground: !enabled ? (dark ? Theme.runBarHover : Theme.off) : checked ? (dark ? Theme.runBarAccent : Theme.accent) : tint

    implicitHeight: 32
    implicitWidth: Math.max(32, contentItem.implicitWidth + 14)
    padding: 0
    spacing: 5
    icon.source: iconName ? 'qrc:/icons/' + iconName + '.svg' : ''
    icon.color: foreground
    icon.width: 20
    icon.height: 20
    palette.buttonText: foreground
    display: text === '' ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon
    background: Rectangle {
        color: root.dark ? (root.down || root.hovered || root.checked ? Theme.runBarHover : 'transparent')
              : root.checked || root.down ? Theme.selected : root.hovered ? Theme.hover : 'transparent'
        border.color: root.dark ? (root.checked ? Theme.runBarAccent : 'transparent')
                     : root.checked ? Theme.accent : root.hovered ? Theme.border : 'transparent'
        radius: Theme.radius
    }
    ToolTip.visible: hovered && tip !== ''
    ToolTip.text: tip
    ToolTip.delay: 400
}
