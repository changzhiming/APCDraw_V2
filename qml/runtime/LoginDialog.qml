import QtQuick 2.14
import QtQuick.Controls 2.14
import QtQuick.Layouts 1.14
import "../shared"
import "../components"

AppDialog {
    id: root
    title: '用户登录'
    iconName: 'user'
    onOpened: { userName.clear(); password.clear(); error.text = ''; userName.forceActiveFocus() }

    function submit() {
        if(Rt.users.login(userName.text, password.text)) close()
        else error.text = '用户名或密码错误'
    }
    contentItem: ColumnLayout {
        AppField { id: userName; placeholderText: '用户名'; Layout.preferredWidth: 240 }
        AppField { id: password; placeholderText: '密码'; echoMode: TextInput.Password; Layout.fillWidth: true; onAccepted: root.submit() }
        Label { id: error; color: Theme.fault }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            AppButton { iconName: 'close'; text: '取消'; onClicked: root.close() }
            AppButton { iconName: 'login'; text: '登录'; primary: true; onClicked: root.submit() }
        }
    }
}
