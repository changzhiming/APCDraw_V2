import QtQuick 2.14
import QtQuick.Controls 2.14
import QtQuick.Window 2.14
import "../shared"

//最小化, 最大化, 关闭
Row {
    id: root
    property var window
    property bool dark: false
    readonly property bool maximized: window.visibility === Window.Maximized

    Repeater {
        model: [{name: 'min', icon: 'win-min'}, {name: 'max', icon: root.maximized ? 'win-restore' : 'win-max'}, {name: 'close', icon: 'close'}]
        ToolButton {
            id: button
            objectName: 'window-' + modelData.name
            readonly property bool closing: modelData.name === 'close'
            width: 42
            height: root.height
            padding: 0
            focusPolicy: Qt.NoFocus
            display: AbstractButton.IconOnly
            icon.source: 'qrc:/icons/' + modelData.icon + '.svg'
            icon.width: 18
            icon.height: 18
            icon.color: closing && hovered ? '#ffffff' : root.dark ? Theme.runBarText : Theme.icon
            background: Rectangle {
                color: button.closing && button.hovered ? Theme.fault
                     : button.hovered ? (root.dark ? Theme.runBarHover : Theme.selected) : 'transparent'
            }
            onClicked: {
                if(closing) root.window.close()
                else if(modelData.name === 'min') root.window.showMinimized()
                else if(root.maximized) root.window.showNormal()
                else root.window.showMaximized()
            }
        }
    }
}
