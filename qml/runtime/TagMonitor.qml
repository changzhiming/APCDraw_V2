import QtQuick 2.14
import QtQuick.Controls 2.14
import QtQuick.Layouts 1.14
import "../shared"
import "../shared/Script.js" as GB
import "../components"

AppDialog {
    id: root
    title: '标签监视 (调试模式)'
    iconName: 'monitor'
    standardButtons: Dialog.Close

    ColumnLayout {
        anchors.fill: parent
        Label {
            id: statistics
            color: Theme.dim
            Timer {
                interval: 1000; repeat: true; triggeredOnStart: true
                running: root.visible
                onTriggered: statistics.text = Rt.statistics()
            }
        }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: root.visible ? Rt.tagNames() : []
            ScrollBar.vertical: ScrollBar {}
            delegate: RowLayout {
                readonly property var value: GB.tag(modelData)
                width: parent ? parent.width : 0
                Label { text: modelData; Layout.preferredWidth: 220; elide: Text.ElideRight }
                Label {
                    text: parent.value === undefined ? '无效' : String(parent.value)
                    color: parent.value === undefined ? Theme.warn : Theme.ok
                    font.family: Theme.mono
                    Layout.fillWidth: true
                }
                AppField { placeholderText: '回车写入'; onAccepted: { GB.write(modelData, text); clear() } }
            }
        }
    }
}
