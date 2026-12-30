import QtQuick 2.14
import QtQuick.Controls 2.14
import QtQuick.Window 2.14
import "../shared"

//带工业风配色和消息提示的主窗口. 不用系统标题栏, 各窗口自己放 WindowDrag 和 WindowButtons
ApplicationWindow {
    id: window
    readonly property var self: window
    visible: true
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowMinimizeButtonHint | Qt.WindowMaximizeButtonHint
    minimumWidth: 640
    minimumHeight: 420
    font.pixelSize: Theme.fontSize

    palette.window: Theme.panel
    palette.windowText: Theme.text
    palette.base: Theme.field
    palette.alternateBase: Theme.header
    palette.text: Theme.text
    palette.button: Theme.header
    palette.buttonText: Theme.text
    palette.brightText: '#ffffff'
    palette.highlight: Theme.accent
    palette.highlightedText: '#ffffff'
    palette.light: Theme.hover
    palette.midlight: Theme.header
    palette.mid: Theme.border
    palette.dark: Theme.off
    palette.shadow: '#8b95a3'
    palette.toolTipBase: '#1f2937'
    palette.toolTipText: '#ffffff'

    background: Rectangle { color: Theme.background }

    WindowResize {
        parent: window.contentItem.parent
        anchors.fill: parent
        z: 10
        window: self
        visible: window.visibility === Window.Windowed
    }

    function showMessage(text) {
        toastText.text = text
        toast.open()
        toastTimer.restart()
    }

    Popup {
        id: toast
        parent: window.overlay
        x: (window.width - width) / 2
        y: window.height - height - 80
        padding: 14
        closePolicy: Popup.NoAutoClose
        background: Rectangle { color: Theme.runBar; border.color: Theme.runBarAccent; radius: Theme.radius }
        contentItem: Label { id: toastText; font.pixelSize: 15; color: '#ffffff' }
    }
    Timer { id: toastTimer; interval: 2200; onTriggered: toast.close() }
}
