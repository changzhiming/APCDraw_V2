import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import App.Native 1.0
import "../page"
import "../shared"
import "../shared/Script.js" as GB
import "../components"

AppWindow {
    id: window

    property var pageData: ({})         //窗口配置
    property var pages: ({})            //已创建的窗口, 第一次打开时才创建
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
        updateRefresh()
    }
    function show(page, holder) {
        page.parent = holder
        page.visible = true
        page.active = true
        updateRefresh()
    }
    //同时显示多个窗口时按最快的周期刷新
    function updateRefresh() {
        var intervals = Object.keys(pages).map(function(name) { return pages[name] })
            .filter(function(page) { return page.active }).map(function(page) { return page.refreshInterval })
        if(intervals.length) Rt.refreshInterval = Math.min.apply(null, intervals)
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
        if(!list.length) return

        startPage = first || list[0]
        var chrome = header.implicitHeight
        var page = pageFor(startPage)
        width = Math.max(800, Math.min(page.width, Screen.desktopAvailableWidth))
        height = Math.min(page.height + chrome, Screen.desktopAvailableHeight)
        openPage(startPage, true)
    }
    onClosing: [currentPage, popupPage, sidePage].forEach(function(page) { if(page) page.active = false })

    Connections {
        target: Rt
        function onFailed(message) { window.showMessage(message) }
        function onAlarmRaised(script) { if(script) GB.runAutomatic(function() { window.runScript(script) }) }
        function onUserChanged() {
            popup.close()
            drawer.close()
            if(currentPage && currentPage.permission > Rt.level) { hide(currentPage); currentPage = null }
            if(!currentPage) openPage(startPage, true)
        }
    }

    header: Rectangle {
        implicitHeight: 32
        color: Theme.field
        Rectangle { width: parent.width; height: 1; anchors.bottom: parent.bottom; color: Theme.border }
        //这一栏同时是窗口标题栏
        WindowDrag { anchors.fill: parent; window: self }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10
            spacing: 8
            Icon { symbol: 'project'; size: 16; color: Theme.accent }
            Label { text: window.projectName; color: Theme.text; font.pixelSize: 14; font.bold: true }
            Item { Layout.fillWidth: true }
            Repeater {
                model: Rt.devices
                Rectangle {
                    implicitHeight: 22
                    implicitWidth: devRow.implicitWidth + 12
                    radius: Theme.radius
                    color: Theme.panel
                    border.color: Theme.border
                    Row {
                        id: devRow
                        anchors.centerIn: parent
                        spacing: 6
                        Led {
                            anchors.verticalCenter: parent.verticalCenter
                            color: modelData.state === '在线' ? Theme.ok : modelData.state === '异常' ? Theme.warn : Theme.fault
                        }
                        Label { anchors.verticalCenter: parent.verticalCenter; text: modelData.name + ' · ' + modelData.state; color: Theme.text; font.pixelSize: Theme.smallSize }
                    }
                }
            }
            ToolBtn {
                implicitHeight: 26
                iconName: 'bell'
                text: Rt.unacked > 0 ? String(Rt.unacked) : ''
                tip: '报警'
                tint: Rt.unacked > 0 ? Theme.fault : Theme.icon
                onClicked: alarmDialog.open()
                SequentialAnimation on opacity {
                    running: Rt.unacked > 0
                    loops: Animation.Infinite
                    alwaysRunToEnd: true
                    NumberAnimation { to: 0.3; duration: 500 }
                    NumberAnimation { to: 1; duration: 500 }
                }
            }
            ToolBtn { implicitHeight: 26; iconName: 'log'; tip: '日志'; visible: Rt.level >= 2; onClicked: logDialog.open() }
            ToolBtn { implicitHeight: 26; iconName: 'monitor'; tip: '变量监视'; visible: debugMode; onClicked: monitor.open() }
            ToolBtn {
                implicitHeight: 26
                visible: Rt.hasUsers
                iconName: Rt.userName === '' ? 'login' : 'logout'
                text: Rt.userName === '' ? '登录' : Rt.userName + ' · ' + window.roleNames[Rt.level]
                tip: Rt.userName === '' ? '' : '退出登录'
                onClicked: Rt.userName === '' ? loginDialog.open() : Rt.logout()
            }
            Label {
                id: clock
                font.family: Theme.mono
                font.pixelSize: Theme.smallSize
                color: Theme.dim
                Timer {
                    interval: 1000; running: true; repeat: true; triggeredOnStart: true
                    onTriggered: clock.text = Qt.formatDateTime(new Date(), 'yyyy-MM-dd hh:mm:ss')
                }
            }
            WindowButtons { Layout.fillHeight: true; Layout.bottomMargin: 2; window: self }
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
