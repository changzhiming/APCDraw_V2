import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../shared"
import "../shared/Script.js" as GB
import "../components"

AppDialog {
    id: root
    title: '变量监视 (调试模式)'
    iconName: 'monitor'
    footer: Item {
        implicitHeight: 46
        AppButton { anchors.right: parent.right; anchors.rightMargin: 14; iconName: 'close'; text: '关闭'; onClicked: root.close() }
    }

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
        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            active: root.visible
            sourceComponent: ListView {
                clip: true
                model: Rt.tagNames()
                ScrollBar.vertical: ScrollBar {}
                delegate: RowLayout {
                    readonly property var value: GB.tag(modelData)
                    readonly property var time: GB.time(modelData)
                    width: parent ? parent.width : 0
                    Label { text: modelData; Layout.preferredWidth: 220; elide: Text.ElideRight }
                    Label {
                        text: parent.value === undefined ? '无效' : String(parent.value)
                        color: parent.value === undefined ? Theme.warn : Theme.ok
                        font.family: Theme.mono
                        Layout.fillWidth: true
                    }
                    Label {
                        readonly property string quality: GB.quality(modelData)
                        text: quality
                        color: quality === '正常' ? Theme.dim : Theme.warn
                        Layout.preferredWidth: 70
                    }
                    Label { text: parent.time ? Qt.formatDateTime(parent.time, 'hh:mm:ss.zzz') : ''; color: Theme.dim; font.family: Theme.mono; Layout.preferredWidth: 110 }
                    AppField { placeholderText: '回车写入'; onAccepted: { GB.write(modelData, text); clear() } }
                }
            }
        }
    }
}
