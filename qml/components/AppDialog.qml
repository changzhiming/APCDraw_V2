import QtQuick 2.14
import QtQuick.Controls 2.14
import "../shared"

Dialog {
    id: dialog
    property string iconName
    anchors.centerIn: Overlay.overlay
    modal: true
    closePolicy: Popup.NoAutoClose
    padding: 14

    header: Rectangle {
        implicitHeight: 42
        color: Theme.header
        Rectangle { width: parent.width; height: 2; color: Theme.accent }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
        Icon { id: image; x: 14; anchors.verticalCenter: parent.verticalCenter; symbol: dialog.iconName; color: Theme.accent }
        Label {
            anchors.left: image.right
            anchors.leftMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: dialog.title
            font.bold: true
            font.pixelSize: 15
        }
    }
    background: Rectangle { color: Theme.panel; border.color: Theme.borderStrong; radius: Theme.radius }
}
