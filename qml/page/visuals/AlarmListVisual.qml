import QtQuick 2.14
import QtQuick.Controls 2.14
import QtQuick.Layouts 1.14
import "../../shared"
import "../../shared/Script.js" as GB
import "../../components"

//画面内的实时报警列表
Rectangle {
    id: root
    property var control
    readonly property var alarms: !control.runMode ? [{time: '12:00:00', level: '一般', message: '报警示例', active: true, acked: false}]
        : control.live && GB.engine ? GB.engine.alarms : []

    color: Theme.field
    border.color: Theme.border
    radius: Theme.radius

    ListView {
        anchors.fill: parent
        anchors.margins: 2
        clip: true
        spacing: 2
        model: root.alarms
        ScrollBar.vertical: ScrollBar {}
        delegate: Rectangle {
            width: parent ? parent.width : 0
            height: root.control.fontSize + 17
            color: Theme.header
            clip: true
            Rectangle { width: 5; height: parent.height; color: Theme.levelColor(modelData.level) }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 3
                Label { text: modelData.time; color: Theme.dim; font.pixelSize: root.control.fontSize }
                Label { text: modelData.level; color: Theme.levelColor(modelData.level); font.bold: true; font.pixelSize: root.control.fontSize }
                Label { Layout.fillWidth: true; elide: Text.ElideRight; text: modelData.message; font.pixelSize: root.control.fontSize }
                Label {
                    text: (modelData.active ? '报警中' : '已恢复') + (modelData.shelved ? ' 已屏蔽' : '')
                    color: modelData.active && !modelData.shelved ? Theme.fault : Theme.dim
                    font.pixelSize: root.control.fontSize
                }
                AppButton {
                    iconName: 'check'; text: modelData.acked ? '已确认' : '确认'
                    implicitHeight: parent.height - 4
                    enabled: root.control.runMode && !modelData.acked && GB.level() >= 1
                    onClicked: GB.engine.acknowledge(modelData.name)
                }
            }
        }
    }
    Label {
        anchors.centerIn: parent
        visible: root.alarms.length === 0
        text: '当前没有报警'
        color: Theme.dim
    }
}
