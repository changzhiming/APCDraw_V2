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

    property var pages: ({})
    property var names: []
    property var currentPage: null
    property var popupPage: null
    property var sidePage: null
    property string startPage: ''
    readonly property var roleNames: ['访客', '操作员', '工程师', '管理员']
    readonly property string projectName: startProject.replace(/^.*\//, '').replace(/\.apc$/i, '')

    title: projectName
    width: 1024
    height: 768

    Component {
        id: pageComponent
        PageView { runMode: true; visible: false }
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
        var page = pages[name]
        if(!page) {
            console.warn('窗口不存在: ' + name)
            return
        }
        if(page.permission > Rt.users.level) {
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
        Project.readAll('page').forEach(function(data) {
            var page = pageComponent.createObject(mainHolder)
            page.load(data)
            var name = page.pageName
            list.push(name)
            pages[name] = page
            if(first === '' && page.windowType === '嵌入式窗口') first = name
        })
        names = list
        if(!list.length) return

        startPage = first || list[0]
        var chrome = header.implicitHeight + nav.implicitHeight + 34
        width = Math.max(800, Math.min(pages[startPage].width, Screen.desktopAvailableWidth))
        height = Math.min(pages[startPage].height + chrome, Screen.desktopAvailableHeight)
        openPage(startPage, true)
    }
    onClosing: [currentPage, popupPage, sidePage].forEach(function(page) { if(page) page.active = false })

    Connections {
        target: Rt
        onFailed: window.showMessage(message)
    }
    Connections {
        target: Rt.alarms
        onRaised: if(script) GB.runAutomatic(function() { window.runScript(script) })
    }
    Connections {
        target: Rt.users
        onChanged: {
            popup.close()
            drawer.close()
            if(currentPage && currentPage.permission > Rt.users.level) { hide(currentPage); currentPage = null }
            if(!currentPage) openPage(startPage, true)
        }
    }

    header: Rectangle {
        implicitHeight: 50
        color: Theme.panel
        Rectangle { width: parent.width; height: 2; anchors.bottom: parent.bottom; color: Theme.accent }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 10
            spacing: 12
            Icon { symbol: 'project'; size: 22; color: Theme.accent }
            Label { text: window.projectName; font.pixelSize: 18; font.bold: true }
            Item { Layout.fillWidth: true }
            Repeater {
                model: Rt.devices
                Row {
                    spacing: 6
                    Icon { anchors.verticalCenter: parent.verticalCenter; symbol: 'device'; color: Theme.dim }
                    Led {
                        anchors.verticalCenter: parent.verticalCenter
                        color: modelData.state === '在线' ? Theme.ok : modelData.state === '异常' ? Theme.warn : Theme.fault
                    }
                    Label { anchors.verticalCenter: parent.verticalCenter; text: modelData.name + ' ' + modelData.state }
                }
            }
            ToolBtn {
                iconName: 'bell'
                text: Rt.alarms.unacked > 0 ? String(Rt.alarms.unacked) : ''
                tip: '报警'
                tint: Rt.alarms.unacked > 0 ? Theme.fault : Theme.icon
                onClicked: alarmDialog.open()
                SequentialAnimation on opacity {
                    running: Rt.alarms.unacked > 0
                    loops: Animation.Infinite
                    alwaysRunToEnd: true
                    NumberAnimation { to: 0.3; duration: 500 }
                    NumberAnimation { to: 1; duration: 500 }
                }
            }
            ToolBtn { iconName: 'log'; tip: '日志'; visible: Rt.users.level >= 2; onClicked: logDialog.open() }
            ToolBtn { iconName: 'monitor'; tip: '标签监视'; visible: debugMode; onClicked: monitor.open() }
            ToolBtn {
                visible: Rt.users.enabled
                iconName: Rt.users.name === '' ? 'login' : 'logout'
                text: Rt.users.name === '' ? '登录' : Rt.users.name + ' · ' + window.roleNames[Rt.users.level]
                tip: Rt.users.name === '' ? '' : '退出登录'
                onClicked: Rt.users.name === '' ? loginDialog.open() : Rt.users.logout()
            }
            Label {
                id: clock
                font.family: Theme.mono
                font.pixelSize: 15
                color: Theme.dim
                Timer {
                    interval: 1000; running: true; repeat: true; triggeredOnStart: true
                    onTriggered: clock.text = Qt.formatDateTime(new Date(), 'yyyy-MM-dd hh:mm:ss')
                }
            }
        }
    }

    footer: Column {
        //最新的未确认报警
        Rectangle {
            readonly property var latest: Rt.alarms.list.filter(function(a) { return !a.acked && !a.shelved })[0]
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
            implicitHeight: 44
            color: Theme.panel
            border.color: Theme.border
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

    LoginDialog { id: loginDialog }
    AlarmDialog { id: alarmDialog; width: window.width * 0.85; height: window.height * 0.7 }
    LogDialog { id: logDialog; width: window.width * 0.85; height: window.height * 0.7 }
    TagMonitor { id: monitor; width: window.width * 0.85; height: window.height * 0.7 }
}
