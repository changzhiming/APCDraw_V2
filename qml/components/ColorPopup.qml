import QtQuick 2.14
import QtQuick.Controls 2.14
import "../shared"

//常用颜色
Popup {
    id: root
    signal picked(string value)
    padding: 8
    background: Rectangle { radius: Theme.radius; color: Theme.panel; border.color: Theme.off }
    Grid {
        columns: 6
        spacing: 4
        Repeater {
            model: ['#000000', '#1f2937', '#475569', '#94a3b8', '#cbd5e1', '#ffffff', '#f1f5f9', '#fef3c7', '#22c55e', '#16a34a', '#d97706', '#ea580c',
                '#dc2626', '#b91c1c', '#1769c4', '#3b9ae8', '#7c3aed', '#0891b2']
            Rectangle {
                width: 24; height: 24; radius: 3
                color: modelData
                border.color: Theme.border
                MouseArea { anchors.fill: parent; onClicked: { root.picked(modelData); root.close() } }
            }
        }
    }
}
