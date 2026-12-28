import QtQuick 2.14
import QtQuick.Controls 2.14
import QtQuick.Layouts 1.14
import "../shared"
import "../components"

AppDialog {
    title: '日志'
    iconName: 'log'
    standardButtons: Dialog.Close
    onAboutToShow: { filter.currentIndex = 0; list.model = Rt.logs() }

    ColumnLayout {
        anchors.fill: parent
        AppComboBox {
            id: filter
            model: ['全部', '登录', '操作', '报警', '系统', '通讯']
            onActivated: list.model = Rt.logs(index === 0 ? '' : textAt(index))
        }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ScrollBar.vertical: ScrollBar {}
            delegate: Label { text: modelData.time + '  ' + modelData.category + '  ' + modelData.user + '  ' + modelData.text; font.family: Theme.mono }
        }
    }
}
