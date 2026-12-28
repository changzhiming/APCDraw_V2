import QtQuick 2.14
import QtQuick.Controls 2.14
import QtQuick.Layouts 1.14
import App.Native 1.0
import "../shared"
import "../components"

//工程文件内的历史版本 (每次保存记录一份, 不含历史数据)
AppDialog {
    id: root
    title: '恢复历史版本'
    iconName: 'history'
    width: 480
    height: 460
    signal restored()

    function show() {
        list.model = Store.snapshots()
        open()
    }
    function restore(id) {
        if(!Store.restore(id)) return
        close()
        restored()
    }

    contentItem: ColumnLayout {
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ScrollBar.vertical: ScrollBar {}
            delegate: ListRow {
                width: parent ? parent.width : 0
                iconName: 'history'
                text: modelData.time + (index === 0 ? '  (最近一次保存)' : '')
                AppButton { text: '恢复'; implicitHeight: 26; onClicked: root.restore(modelData.id) }
            }
        }
        AppButton { Layout.alignment: Qt.AlignRight; iconName: 'close'; text: '关闭'; onClicked: root.close() }
    }
}
