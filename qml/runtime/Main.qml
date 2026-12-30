import QtQuick 2.14
import QtQuick.Controls 2.14
import QtQuick.Layouts 1.14
import QtQuick.Window 2.14
import App.Native 1.0
import "../page"
import "../shared"
import "../shared/Script.js" as GB
import "../components"

AppWindow {
    id: window

    property var pageData: ({})         //窗口配置
    property var pages: ({})            //已创建的窗口, 第一次打开时才创建
    property var names: []
    property var currentPage: null
    property var popupPage: null
    property var sidePage: null
    property string startPage: ''
    readonly property alias confirmDialog: confirmDialog
    readonly property var roleNames: ['访客', '操作员', '工程师', '管理员']
    readonly property string projectName: startProject.replace(/^.*\//, '').replace(/\.apc$/i, '')

    title: projectName
    width: 1024
    height: 768

    Component {
        id: pageComponent
        PageView { runMode: true; visible: false }
    }

    function pageFor(name) {
        if(!pages[name] && pageData[name]) {
            pages[name] = pageComponent.createObject(mainHolder)
            pages[name].load(pageData[name])
        }
        return pages[name]
    }
    function hide(page) {
        if(page) { page.active = false; page.visible = false }
    }
    function show(page, holder) {
        page.parent = holder
        page.visible = true
        page.active = true
    }
    function openPage(name, quiet) {
        var page = pageFor(name)
        if(!page) {
            console.warn('窗口不存在: ' + name)
            return
        }
        if(page.permission > Rt.level) {
            if(!quiet) showMessage('权限不足')
            return
        }
        if(page.windowType === '弹出式窗口') {
            if(popupPage !== page) hide(popupPage)
            popupPage = page
            show(page, popupHolder)
            popup.open()
        } else if(page.windowType === '侧边栏窗口') {
            if(sidePage !== page) hide(sidePage)
            sidePage = page
            show(page, drawerHolder)
            drawer.open()
        } else {
            popup.close()
            drawer.close()
            if(currentPage !== page) hide(currentPage)
            currentPage = page
            show(page, mainHolder)
        }
    }
    function closePage(name) {
        if(popupPage && popupPage === pages[name]) popup.close()
        if(sidePage && sidePage === pages[name]) drawer.close()
    }
    function confirm(text, action) {
        confirmDialog.question = text
        confirmDialog.action = action
        confirmDialog.open()
    }
    //报警脚本
    function runScript(script) {
        try {
            eval(script)
        } catch(error) {
            console.warn('报警脚本错误: ' + error)
        }
    }

    Component.onCompleted: {
        GB.engine = Rt
        GB.navigator = window
        Store.open(startProject)

        var list = []
        var first = ''
        Project.readStored('page').forEach(function(data) {
            var name = data.pageInfo.pageName
            list.push(name)
            pageData[name] = data
            if(first === '' && data.pageInfo.windowType === '嵌入式窗口') first = name
        })
        names = list
        if(!list.length) return

        startPage = first || list[0]
        var chrome = header.implicitHeight + nav.implicitHeight + 34
        var page = pageFor(startPage)
        width = Math.max(800, Math.min(page.width, Screen.desktopAvailableWidth))
        height = Math.min(page.height + chrome, Screen.desktopAvailableHeight)
        openPage(startPage, true)
    }
    onClosing: [currentPage, popupPage, sidePage].forEach(function(page) { if(page) page.active = false })

    Connections {
        target: Rt
        onFailed: window.showMessage(message)
        onAlarmRaised: if(script) GB.runAutomatic(function() { window.runScript(script) })
        onUserChanged: {
            popup.close()
            drawer.close()
            if(currentPage && currentPage.permission > Rt.level) { hide(currentPage); currentPage = null }
            if(!currentPage) openPage(startPage, true)
        }
    }

    header: Rectangle {
        implicitHeight: 48
        color: Theme.runBar
        Rectangle { width: parent.width; height: 2; anchors.bottom: parent.bottom; color: Theme.runBarAccent }
        //这一栏同时是窗口标题栏
        WindowDrag { anchors.fill: parent; window: self }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            spacing: 12
            Icon { symbol: 'project'; size: 20; color: Theme.runBarAccent }
            Label { text: window.projectName; color: Theme.runBarText; font.pixelSize: 17; font.bold: true }
            Item { Layout.fillWidth: true }
            Repeater {
                model: Rt.devices
                Rectangle {
                    implicitHeight: 26
                    implicitWidth: devRow.implicitWidth + 16
                    radius: Theme.radius
                    color: Theme.runBarHover
                    border.color: '#3f5466'
                    Row {
                        id: devRow
                        anchors.centerIn: parent
                        spacing: 6
                        Led {
                            anchors.verticalCenter: parent.verticalCenter
                            color: modelData.state === '在线' ? Theme.ok : modelData.state === '异常' ? Theme.warn : Theme.fault
                        }
                        Label { anchors.verticalCenter: parent.verticalCenter; text: modelData.name + ' · ' + modelData.state; color: Theme.runBarText; font.pixelSize: Theme.smallSize }
                    }
                }
            }
            ToolBtn {
                iconName: 'bell'
                text: Rt.unacked > 0 ? String(Rt.unacked) : ''
                tip: '报警'
                dark: true
                tint: Rt.unacked > 0 ? '#ff6b5e' : Theme.runBarText
                onClicked: alarmDialog.open()
                SequentialAnimation on opacity {
                    running: Rt.unacked > 0
                    loops: Animation.Infinite
                    alwaysRunToEnd: true
                    NumberAnimation { to: 0.3; duration: 500 }
                    NumberAnimation { to: 1; duration: 500 }
                }
            }
            ToolBtn { dark: true; iconName: 'log'; tip: '日志'; visible: Rt.level >= 2; onClicked: logDialog.open() }
            ToolBtn { dark: true; iconName: 'monitor'; tip: '变量监视'; visible: debugMode; onClicked: monitor.open() }
            ToolBtn {
                dark: true
                visible: Rt.hasUsers
                iconName: Rt.userName === '' ? 'login' : 'logout'
                text: Rt.userName === '' ? '登录' : Rt.userName + ' · ' + window.roleNames[Rt.level]
                tip: Rt.userName === '' ? '' : '退出登录'
                onClicked: Rt.userName === '' ? loginDialog.open() : Rt.logout()
            }
            Label {
                id: clock
                font.family: Theme.mono
                font.pixelSize: 14
                color: Theme.runBarDim
                Timer {
                    interval: 1000; running: true; repeat: true; triggeredOnStart: true
                    onTriggered: clock.text = Qt.formatDateTime(new Date(), 'yyyy-MM-dd hh:mm:ss')
                }
            }
            WindowButtons { Layout.fillHeight: true; Layout.bottomMargin: 2; window: self; dark: true }
        }
    }

    footer: Column {
        //最新的未确认报警
        Rectangle {
            readonly property var latest: Rt.alarms.filter(function(a) { return !a.acked && !a.shelved })[0]
            width: parent.width
            height: visible ? 28 : 0
            visible: latest !== undefined
            color: latest ? Theme.levelColor(latest.level) : 'transparent'
            Row {
                x: 10
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8
                Icon { anchors.verticalCenter: parent.verticalCenter; symbol: 'bell'; color: '#ffffff'; size: 16 }
                Label {
                    color: '#ffffff'
                    font.bold: true
                    text: parent.parent.latest ? parent.parent.latest.time + '  [' + parent.parent.latest.level + '] ' + parent.parent.latest.message + (parent.parent.latest.active ? '' : ' (已恢复)') : ''
                }
            }
            MouseArea { anchors.fill: parent; onClicked: alarmDialog.open() }
        }
        //画面导航
        Rectangle {
            id: nav
            width: parent.width
            implicitHeight: 42
            color: Theme.chrome
            Rectangle { width: parent.width; height: 1; color: Theme.borderStrong }
            ListView {
                anchors.fill: parent
                anchors.margins: 5
                orientation: ListView.Horizontal
                spacing: 4
                clip: true
                model: window.names
                delegate: ToolBtn {
                    height: 34
                    implicitWidth: Math.max(110, contentItem.implicitWidth + 24)
                    iconName: 'window'
                    text: modelData
                    checked: window.currentPage !== null && window.currentPage.pageName === modelData
                    onClicked: window.openPage(modelData)
                }
            }
        }
    }

    Item {
        id: mainHolder
        anchors.fill: parent
    }
    Label {
        anchors.centerIn: parent
        visible: window.currentPage === null
        text: '请登录后访问'
        font.pixelSize: 24
        color: Theme.dim
    }

    Popup {
        id: popup
        anchors.centerIn: Overlay.overlay
        padding: 2
        modal: true
        width: popupPage ? popupPage.width + 4 : 0
        height: popupPage ? popupPage.height + 4 : 0
        background: Rectangle { color: Theme.accent }
        contentItem: Item { id: popupHolder; clip: true }
        onClosed: { hide(popupPage); popupPage = null }
    }
    Drawer {
        id: drawer
        width: sidePage ? Math.min(sidePage.width, window.width) : 0
        height: window.height
        interactive: sidePage !== null
        Item { id: drawerHolder; anchors.fill: parent }
        onClosed: { hide(sidePage); sidePage = null }
    }

    AppDialog {
        id: confirmDialog
        property string question
        property var action
        title: '操作确认'
        iconName: 'warning'
        contentItem: ColumnLayout {
            spacing: 16
            Label { text: confirmDialog.question; font.pixelSize: 15; Layout.minimumWidth: 260 }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                AppButton { iconName: 'close'; text: '取消'; onClicked: confirmDialog.close() }
                AppButton { iconName: 'check'; text: '确认'; primary: true; onClicked: { confirmDialog.close(); confirmDialog.action() } }
            }
        }
    }
    LoginDialog { id: loginDialog }
    AlarmDialog { id: alarmDialog; width: window.width * 0.85; height: window.height * 0.7 }
    LogDialog { id: logDialog; width: window.width * 0.85; height: window.height * 0.7 }
    TagMonitor { id: monitor; objectName: 'monitor'; width: window.width * 0.85; height: window.height * 0.7 }
}
