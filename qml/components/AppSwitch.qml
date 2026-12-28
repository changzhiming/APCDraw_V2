import QtQuick 2.14
import QtQuick.Controls 2.14
import "../shared"

Switch {
    id: root
    implicitHeight: Theme.fieldHeight
    implicitWidth: 34
    padding: 0
    indicator: Rectangle {
        y: (root.height - height) / 2
        width: 34
        height: 18
        radius: 9
        color: root.checked ? Theme.accent : Theme.off
        Rectangle {
            x: root.checked ? 18 : 2
            y: 2
            width: 14
            height: 14
            radius: 7
            color: '#ffffff'
            Behavior on x { NumberAnimation { duration: 100 } }
        }
    }
    contentItem: Item {}
}
