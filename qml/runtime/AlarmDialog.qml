import QtQuick 2.14
import QtQuick.Controls 2.14
import QtQuick.Layouts 1.14
import "../shared"
import "../components"

AppDialog {
    id: root
    title: '报警'
    iconName: 'bell'
    footer: Item {
        implicitHeight: 46
        AppButton { anchors.right: parent.right; anchors.rightMargin: 14; iconName: 'close'; text: '关闭'; onClicked: root.close() }
    }

    ListView {
        anchors.fill: parent
        clip: true
        spacing: 2
        model: Rt.alarms.list
        ScrollBar.vertical: ScrollBar {}
        delegate: Rectangle {
            width: parent ? parent.width : 0
            height: 36
            color: Theme.header
            Rectangle { width: 6; height: parent.height; color: Theme.levelColor(modelData.level) }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 4
                Label { text: modelData.time; font.family: Theme.mono; color: Theme.dim }
                Label { text: modelData.level; color: Theme.levelColor(modelData.level); font.bold: true }
                Label { Layout.fillWidth: true; elide: Text.ElideRight; text: modelData.message }
                Label {
                    text: (modelData.active ? '报警中' : '已恢复') + (modelData.acked ? ' 已确认' : '') + (modelData.shelved ? ' 已屏蔽' : '')
                    color: modelData.active && !modelData.shelved ? Theme.fault : Theme.dim
                }
                AppButton { iconName: 'check'; text: '确认'; implicitHeight: 28; enabled: Rt.users.level >= 1 && !modelData.acked; onClicked: Rt.alarms.acknowledge(modelData.name) }
                AppButton { iconName: modelData.shelved ? 'bell' : 'mute'; text: modelData.shelved ? '解除屏蔽' : '屏蔽'; implicitHeight: 28; enabled: Rt.users.level >= 1; onClicked: Rt.alarms.shelve(modelData.name, !modelData.shelved) }
            }
        }
    }
}
