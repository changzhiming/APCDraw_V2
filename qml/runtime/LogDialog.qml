import QtQuick 2.14
import QtQuick.Controls 2.14
import QtQuick.Layouts 1.14
import "../shared"
import "../components"

AppDialog {
    id: root
    title: '日志'
    iconName: 'log'
    footer: Item {
        implicitHeight: 46
        AppButton { anchors.right: parent.right; anchors.rightMargin: 14; iconName: 'close'; text: '关闭'; onClicked: root.close() }
    }
    onAboutToShow: { filter.currentIndex = 0; load('') }

    function load(category) { Rt.logs(category, function(rows) { list.model = rows }) }

    ColumnLayout {
        anchors.fill: parent
        AppComboBox {
            id: filter
            model: ['全部', '登录', '操作', '报警', '系统', '通讯']
            onActivated: load(index === 0 ? '' : textAt(index))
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
