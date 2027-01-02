import QtQuick
import QtCore
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import App.Native 1.0
import "../shared"
import "../shared/Schema.js" as Schema
import "../shared/Registry.js" as Registry
import "../components"

AppWindow {
    id: window

    property var recent: []
    property var pendingAction: null
    property string leftTab         //展开的面板, 空串为收起
    property string rightTab
    readonly property alias editor: editor
    readonly property alias canvas: canvas
    readonly property alias tableEditor: tableEditor
    readonly property alias deviceDialog: deviceDialog
    readonly property alias snapshotDialog: snapshotDialog
    readonly property alias imageLibrary: imageLibrary
    readonly property bool hasPage: editor.current !== null
    readonly property bool hasSelection: editor.selection.length > 0

    width: 1440
    height: 900
    title: '组态编辑 - ' + (Project.isOpen ? Project.path + (editor.modified ? ' *' : '') : '未打开工程')
    minimumWidth: 900

    //---- 工程操作 ----
    function commit() { editor.forceActiveFocus() }
    //有未保存修改时先询问
    function guard(action) {
        commit()
        if(!editor.modified) return action()
        pendingAction = action
        unsavedDialog.open()
    }
    function opened() {
        System.addRecentProject(Project.path)
        recent = System.recentProjects()
        editor.reload()
    }
    function openPath(path) {
        if(Store.open(path)) opened()
        else showMessage('打开失败: ' + Store.error())
    }
    function createPath(path) {
        if(Store.create(path)) opened()
        else showMessage('创建工程失败')
    }
    function save() {
        commit()
        return editor.save()
    }
    //先写入新文件再保存, 原工程保持上次保存的内容
    function saveAs(path) {
        commit()
        if(!Store.saveAs(path)) return showMessage('另存失败')
        editor.save()
        System.addRecentProject(Project.path)
        recent = System.recentProjects()
    }
    function run() {
        if(save() && !System.runProject(Project.path)) showMessage('无法启动 apcrun')
    }
    function removeDevice(name) {
        var count = Project.readAll('tag').filter(function(t) { return t.device === name }).length
        confirmDialog.ask('删除设备 "' + name + '"?' + (count ? '\n有 ' + count + ' 个变量正在使用它, 删除后需要重新指定设备。' : ''), function() {
            editor.step()
            Project.removeDevice(name)
        })
    }

    //---- 数据配置 ----
    //修改只在内存中, 保存工程时才写入
    function editTags() {
        editor.step()
        var devices = Project.deviceNames()
        tableEditor.edit({title: '变量管理', icon: 'tag', noun: '变量', csv: true,
            fields: Schema.tagFields(devices, function() { return tableEditor.rows.map(function(r) { return r.name }) }),
            columns: Schema.tagColumns, rows: Project.readAll('tag').map(Schema.upgradeTag),
            validate: function(rows) { return Schema.checkTags(rows, devices) }, apply: function(rows) {
                var renamed = {}, changed = false
                rows.forEach(function(r) { if(r._orig && r._orig !== r.name) { renamed[r._orig] = r.name; changed = true } })
                Project.writeAll('tag', rows)
                if(changed) {
                    Project.writeAll('alarm', Project.readAll('alarm').map(function(a) {
                        return renamed.hasOwnProperty(a.tag) ? Object.assign(a, {tag: renamed[a.tag]}) : a
                    }))
                    Project.writeAll('task', Project.readAll('task').map(function(task) { return Schema.renameInTask(task, renamed) }))
                    editor.renameTags(renamed)
                }
                warnMissingTags(rows)
            }})
    }
    //删除变量后提示仍在引用它的控件和报警
    function warnMissingTags(rows) {
        var known = Object.create(null)
        rows.forEach(function(r) { known[r.name] = true })
        var used = editor.boundTags()
        Project.readAll('alarm').forEach(function(a) { used[a.tag] = true })
        Project.readAll('task').forEach(function(task) {
            Schema.taskTags(task).forEach(function(name) { used[name] = true })
        })
        var missing = Object.keys(used).filter(function(name) { return !known[name] })
        if(missing.length) showMessage('控件, 报警或任务仍在引用不存在的变量: ' + missing.slice(0, 5).join(', ') + (missing.length > 5 ? ' 等' : ''))
    }
    function editAlarms() {
        editor.step()
        var tags = Project.readAll('tag').map(function(t) { return t.name })
        tableEditor.edit({title: '报警配置', icon: 'bell', noun: '报警', csv: true, fields: Schema.alarmFields(tags), columns: Schema.alarmColumns,
            rows: Project.readAll('alarm'), validate: Schema.checkAlarms,
            apply: function(rows) { Project.writeAll('alarm', rows) }})
    }
    //周期检查条件, 成立时写变量; 在采集线程运行, 与显示哪个窗口无关
    function editTasks() {
        editor.step()
        var tags = Project.readAll('tag')
        tableEditor.edit({title: '后台任务', icon: 'task', noun: '任务', csv: true, detailWidth: 460,
            fields: Schema.taskFields(tags.map(function(t) { return t.name })), columns: Schema.taskColumns,
            rows: Project.readAll('task'), validate: function(rows) { return Schema.checkTasks(rows, tags) },
            apply: function(rows) { Project.writeAll('task', rows) }})
    }
    function editRows(kind) {
        if(kind === 'alarm') editAlarms()
        else editTasks()
    }
    function removeRow(kind, name) {
        confirmDialog.ask('删除' + (kind === 'alarm' ? '报警' : '任务') + ' "' + name + '"?', function() {
            editor.step()
            Project.writeAll(kind, Project.readAll(kind).filter(function(r) { return r.name !== name }))
        })
    }
    function editUsers() {
        editor.step()
        tableEditor.edit({title: '用户权限', icon: 'users', noun: '用户', fields: Schema.userFields, columns: Schema.userColumns,
            rows: Project.readAll('user'), validate: Schema.checkUsers, apply: function(rows) {
                Project.writeAll('user', rows.map(function(r) {
                    var user = {name: r.name, role: r.role, salt: r.salt, hash: r.hash}
                    if(r.password) {
                        user.salt = System.randomSalt()
                        user.hash = System.hashPassword(r.password, user.salt)
                    }
                    return user
                }))
            }})
    }

    //下次启动时恢复两侧面板
    Settings {
        category: 'editor'
        property alias leftTab: window.leftTab
        property alias rightTab: window.rightTab
    }

    Component.onCompleted: {
        editor.host = canvas.host
        recent = System.recentProjects()
        if(recent.length) openPath(recent[0])
    }
    onClosing: function(close) {
        commit()
        if(editor.modified) {
            close.accepted = false
            guard(Qt.quit)
        }
    }

    Editor {
        id: editor
        focus: true
        onMessage: function(text) { window.showMessage(text) }
        onContextMenuRequested: contextMenu.popup()
    }

    //---- 动作 ----
    Action { id: newAction; text: '新建工程'; shortcut: 'Ctrl+N'; icon.source: 'qrc:/icons/new.svg'; enabled: true; onTriggered: window.guard(function() { newDialog.open() }) }
    Action { id: openAction; text: '打开工程'; shortcut: 'Ctrl+O'; icon.source: 'qrc:/icons/open.svg'; enabled: true; onTriggered: window.guard(function() { openDialog.open() }) }
    Action { id: saveAction; text: '保存工程'; shortcut: 'Ctrl+S'; icon.source: 'qrc:/icons/save.svg'; enabled: Project.isOpen; onTriggered: window.save() }
    Action { id: saveAsAction; text: '另存为'; shortcut: 'Ctrl+Shift+S'; icon.source: 'qrc:/icons/save-as.svg'; enabled: Project.isOpen; onTriggered: saveAsDialog.open() }
    Action { id: restoreAction; text: '恢复历史版本'; icon.source: 'qrc:/icons/history.svg'; enabled: Project.isOpen; onTriggered: window.guard(function() { snapshotDialog.show() }) }
    Action { id: exitAction; text: '退出'; icon.source: 'qrc:/icons/exit.svg'; enabled: true; onTriggered: window.close() }
    Action { id: newPageAction; text: '新建窗口'; shortcut: 'Ctrl+W'; icon.source: 'qrc:/icons/window.svg'; enabled: Project.isOpen; onTriggered: editor.addPage() }
    Action { id: undoAction; text: '撤销'; shortcut: 'Ctrl+Z'; icon.source: 'qrc:/icons/undo.svg'; enabled: editor.canUndo; onTriggered: editor.undo() }
    Action { id: redoAction; text: '重做'; shortcut: 'Ctrl+Y'; icon.source: 'qrc:/icons/redo.svg'; enabled: editor.canRedo; onTriggered: editor.redo() }
    Action { id: runAction; text: '运行工程'; shortcut: 'F5'; icon.source: 'qrc:/icons/live.svg'; enabled: Project.isOpen; onTriggered: window.run() }
    Action { id: copyAction; text: '复制'; shortcut: 'Ctrl+C'; icon.source: 'qrc:/icons/copy.svg'; enabled: window.hasSelection; onTriggered: editor.copy() }
    Action { id: pasteAction; text: '粘贴'; shortcut: 'Ctrl+V'; icon.source: 'qrc:/icons/paste.svg'; enabled: window.hasPage && editor.clipboard.length > 0; onTriggered: editor.paste() }
    Action { id: deleteAction; text: '删除'; shortcut: 'Del'; icon.source: 'qrc:/icons/delete.svg'; enabled: window.hasSelection; onTriggered: editor.deleteSelection() }
    Action { id: leftAction; text: '左对齐'; shortcut: 'Ctrl+Alt+L'; icon.source: 'qrc:/icons/align-left.svg'; enabled: window.hasSelection; onTriggered: editor.align('left') }
    Action { id: rightAction; text: '右对齐'; shortcut: 'Ctrl+Alt+R'; icon.source: 'qrc:/icons/align-right.svg'; enabled: window.hasSelection; onTriggered: editor.align('right') }
    Action { id: topAction; text: '上对齐'; shortcut: 'Ctrl+Alt+T'; icon.source: 'qrc:/icons/align-top.svg'; enabled: window.hasSelection; onTriggered: editor.align('top') }
    Action { id: bottomAction; text: '下对齐'; shortcut: 'Ctrl+Alt+B'; icon.source: 'qrc:/icons/align-bottom.svg'; enabled: window.hasSelection; onTriggered: editor.align('bottom') }
    Action { id: horizontalAction; text: '水平分布'; shortcut: 'Ctrl+Alt+H'; icon.source: 'qrc:/icons/distribute-h.svg'; enabled: window.hasSelection; onTriggered: editor.align('horizontal') }
    Action { id: verticalAction; text: '垂直分布'; shortcut: 'Ctrl+Alt+V'; icon.source: 'qrc:/icons/distribute-v.svg'; enabled: window.hasSelection; onTriggered: editor.align('vertical') }
    Action { id: frontAction; text: '置顶'; icon.source: 'qrc:/icons/front.svg'; enabled: window.hasSelection; onTriggered: editor.orderLayer(true) }
    Action { id: backAction; text: '置底'; icon.source: 'qrc:/icons/back.svg'; enabled: window.hasSelection; onTriggered: editor.orderLayer(false) }
    Action { id: zoomInAction; text: '放大'; shortcut: 'Ctrl+='; icon.source: 'qrc:/icons/zoom-in.svg'; enabled: true; onTriggered: canvas.setZoom(canvas.zoom * 1.2) }
    Action { id: zoomOutAction; text: '缩小'; shortcut: 'Ctrl+-'; icon.source: 'qrc:/icons/zoom-out.svg'; enabled: true; onTriggered: canvas.setZoom(canvas.zoom / 1.2) }
    Action { id: zoomResetAction; text: '实际大小'; shortcut: 'Ctrl+0'; icon.source: 'qrc:/icons/zoom-reset.svg'; enabled: true; onTriggered: canvas.setZoom(1) }
    Action { id: deviceAction; text: '新建设备'; icon.source: 'qrc:/icons/device.svg'; enabled: Project.isOpen; onTriggered: deviceDialog.edit('') }
    Action { id: tagAction; text: '变量管理'; icon.source: 'qrc:/icons/tag.svg'; enabled: Project.isOpen; onTriggered: window.editTags() }
    Action { id: alarmAction; text: '报警配置'; icon.source: 'qrc:/icons/bell.svg'; enabled: Project.isOpen; onTriggered: window.editAlarms() }
    Action { id: taskAction; text: '后台任务'; icon.source: 'qrc:/icons/task.svg'; enabled: Project.isOpen; onTriggered: window.editTasks() }
    Action { id: userAction; text: '用户权限'; icon.source: 'qrc:/icons/users.svg'; enabled: Project.isOpen; onTriggered: window.editUsers() }
    Action { id: libraryAction; text: '图库'; icon.source: 'qrc:/icons/image.svg'; enabled: Project.isOpen; onTriggered: imageLibrary.manage() }
    Action { id: snapAction; text: '网格吸附'; icon.source: 'qrc:/icons/grid.svg'; checkable: true; checked: true; onToggled: editor.snap = checked ? 10 : 0 }

    Shortcut { sequence: 'Ctrl+A'; onActivated: editor.selectAll() }
    Shortcut { sequence: 'Escape'; onActivated: { editor.tool = ''; editor.setSelection([]) } }
    Shortcut { sequence: 'Left'; onActivated: editor.nudge(-1, 0) }
    Shortcut { sequence: 'Right'; onActivated: editor.nudge(1, 0) }
    Shortcut { sequence: 'Up'; onActivated: editor.nudge(0, -1) }
    Shortcut { sequence: 'Down'; onActivated: editor.nudge(0, 1) }

    //自定义标题栏: 图标, 菜单, 工程路径, 窗口按钮
    menuBar: Rectangle {
        implicitHeight: 34
        color: Theme.chrome
        Rectangle { width: parent.width; height: 2; color: Theme.accent }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
        WindowDrag { anchors.fill: parent; window: self }
        Icon { id: logo; x: 10; anchors.verticalCenter: parent.verticalCenter; symbol: 'project'; color: Theme.accent }
        MenuBar {
            id: menus
            anchors.left: logo.right
            anchors.leftMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            padding: 0
            background: null
            Menu {
                title: '文件(&F)'
                MenuItem { action: newAction }
                MenuItem { action: openAction }
                Menu {
                    id: recentMenu
                    title: '最近工程'
                    Instantiator {
                        model: window.recent
                        delegate: MenuItem { icon.source: 'qrc:/icons/project.svg'; text: modelData; onTriggered: window.guard(function() { window.openPath(modelData) }) }
                        onObjectAdded: function(index, object) { recentMenu.insertItem(index, object) }
                        onObjectRemoved: function(index, object) { recentMenu.removeItem(object) }
                    }
                }
                MenuItem { action: saveAction }
                MenuItem { action: saveAsAction }
                MenuItem { action: restoreAction }
                MenuSeparator {}
                MenuItem { action: runAction }
                MenuSeparator {}
                MenuItem { action: exitAction }
            }
            Menu {
                title: '编辑(&E)'
                MenuItem { action: undoAction }
                MenuItem { action: redoAction }
                MenuSeparator {}
                MenuItem { action: copyAction }
                MenuItem { action: pasteAction }
                MenuItem { action: deleteAction }
                MenuSeparator {}
                MenuItem { action: leftAction }
                MenuItem { action: rightAction }
                MenuItem { action: topAction }
                MenuItem { action: bottomAction }
                MenuItem { action: horizontalAction }
                MenuItem { action: verticalAction }
            }
            Menu {
                title: '画面(&P)'
                MenuItem { action: newPageAction }
                MenuSeparator {}
                MenuItem { action: frontAction }
                MenuItem { action: backAction }
                MenuItem { action: snapAction }
                MenuSeparator {}
                MenuItem { action: zoomInAction }
                MenuItem { action: zoomOutAction }
                MenuItem { action: zoomResetAction }
            }
            Menu {
                title: '数据(&T)'
                MenuItem { action: deviceAction }
                MenuItem { action: tagAction }
                MenuItem { action: alarmAction }
                MenuItem { action: taskAction }
                MenuItem { action: userAction }
                MenuSeparator {}
                MenuItem { action: libraryAction }
            }
        }
        Label {
            anchors.left: menus.right
            anchors.right: windowButtons.left
            anchors.margins: 12
            anchors.verticalCenter: parent.verticalCenter
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideMiddle
            text: window.title
            color: Theme.dim
        }
        WindowButtons { id: windowButtons; anchors.right: parent.right; y: 2; height: parent.height - 3; window: self }
    }

    header: Rectangle {
        implicitHeight: 40
        color: Theme.panel
        Rectangle { width: parent.width; height: 1; anchors.bottom: parent.bottom; color: Theme.border }
        Row {
            anchors.verticalCenter: parent.verticalCenter
            x: 8
            spacing: 2
            Repeater {
                model: [newAction, openAction, saveAction, saveAsAction, restoreAction, null,
                    undoAction, redoAction, null, newPageAction, null, copyAction, pasteAction, deleteAction, null,
                    leftAction, rightAction, topAction, bottomAction, horizontalAction, verticalAction, null,
                    frontAction, backAction, snapAction, null, zoomInAction, zoomOutAction, zoomResetAction, null,
                    deviceAction, tagAction, alarmAction, taskAction, userAction, libraryAction, null, runAction]
                Loader {
                    property var entry: modelData
                    sourceComponent: entry ? button : separator
                }
            }
        }
    }
    Component {
        id: button
        ToolBtn {
            action: parent.entry
            text: ''
            icon.source: parent.entry.icon.source
            icon.color: foreground
            tip: parent.entry.text + (parent.entry.shortcut ? ' (' + parent.entry.shortcut + ')' : '')
        }
    }
    Component {
        id: separator
        Item {
            implicitWidth: 11
            implicitHeight: 32
            Rectangle { x: 5; y: 6; width: 1; height: 20; color: Theme.border }
        }
    }

    footer: Rectangle {
        implicitHeight: 26
        color: Theme.chrome
        Rectangle { width: parent.width; height: 1; color: Theme.border }
        Row {
            anchors.verticalCenter: parent.verticalCenter
            x: 10
            spacing: 12
            Row {
                spacing: 6
                Led { anchors.verticalCenter: parent.verticalCenter; color: !Project.isOpen ? Theme.off : editor.modified ? Theme.warn : Theme.ok }
                Label { text: !Project.isOpen ? '无工程' : editor.modified ? '未保存' : '已保存'; font.pixelSize: Theme.smallSize }
            }
            Rectangle { width: 1; height: 14; anchors.verticalCenter: parent.verticalCenter; color: Theme.borderStrong }
            Row {
                spacing: 5
                Icon { anchors.verticalCenter: parent.verticalCenter; size: 13; symbol: editor.tool ? Registry.icons[editor.tool] : 'pointer' }
                Label { text: editor.tool || '选择'; font.pixelSize: Theme.smallSize }
            }
            Rectangle { width: 1; height: 14; anchors.verticalCenter: parent.verticalCenter; color: Theme.borderStrong }
            Row {
                spacing: 5
                Icon { anchors.verticalCenter: parent.verticalCenter; size: 13; symbol: 'zoom-in' }
                Label { text: Math.round(canvas.zoom * 100) + '%'; font.family: Theme.mono; font.pixelSize: Theme.smallSize }
            }
            Rectangle { width: 1; height: 14; anchors.verticalCenter: parent.verticalCenter; color: Theme.borderStrong }
            Label { anchors.verticalCenter: parent.verticalCenter; text: '已选 ' + editor.selection.length; color: Theme.dim; font.pixelSize: Theme.smallSize }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                readonly property var one: editor.selection.length === 1 && editor.revision >= 0 ? editor.selection[0] : null
                text: one ? 'X ' + Math.round(one.x) + '  Y ' + Math.round(one.y) + '  W ' + Math.round(one.width) + '  H ' + Math.round(one.height) : ''
                font.family: Theme.mono
                font.pixelSize: Theme.smallSize
                color: Theme.accent
            }
        }
    }

    SideTabs {
        id: leftTabs
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        current: window.leftTab
        tabs: [{key: 'windows', title: '窗口', icon: 'window'}, {key: 'devices', title: '设备', icon: 'device'},
               {key: 'tags', title: '变量', icon: 'tag'}, {key: 'alarms', title: '报警', icon: 'bell'},
               {key: 'tasks', title: '任务', icon: 'task'}, {key: 'library', title: '控件', icon: 't-rect'}]
        onPicked: function(key) { window.commit(); window.leftTab = key }
    }
    SideTabs {
        id: rightTabs
        onRight: true
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        current: window.rightTab
        tabs: [{key: 'properties', title: '属性', icon: 'edit'}]
        onPicked: function(key) { window.commit(); window.rightTab = key }     //先提交正在编辑的属性
    }
    Sidebar {
        id: sidebar
        objectName: 'sidebar'
        editor: editor
        tab: window.leftTab
        visible: tab !== ''
        width: 250
        anchors.left: leftTabs.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        onEditDevice: deviceDialog.edit(name)
        onDeleteDevice: window.removeDevice(name)
        onEditTags: function(name) {
            window.editTags()
            if(name) tableEditor.locate(name)
        }
        onAddRow: function(kind) { window.editRows(kind); tableEditor.add() }
        onEditRow: function(kind, name) { window.editRows(kind); tableEditor.locate(name) }
        onDeleteRow: function(kind, name) { window.removeRow(kind, name) }
    }
    PropertyPanel {
        id: properties
        objectName: 'properties'
        picker: imageLibrary
        editor: editor
        visible: window.rightTab === 'properties'
        width: 320
        anchors.right: rightTabs.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
    }
    EditorCanvas {
        id: canvas
        editor: editor
        anchors.left: sidebar.visible ? sidebar.right : leftTabs.right
        anchors.right: properties.visible ? properties.left : rightTabs.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
    }

    Menu {
        id: contextMenu
        MenuItem { action: copyAction }
        MenuItem { action: pasteAction }
        MenuItem { action: deleteAction }
        MenuSeparator {}
        MenuItem { action: frontAction }
        MenuItem { action: backAction }
    }

    TableEditor { id: tableEditor }
    ImageLibrary { id: imageLibrary; editor: editor }
    SnapshotDialog {
        id: snapshotDialog
        onRestored: { window.opened(); window.showMessage('已恢复') }
    }
    DeviceDialog {
        id: deviceDialog
    }
    AppDialog {
        id: confirmDialog
        property var action
        function ask(text, callback) { question.text = text; action = callback; open() }
        title: '请确认'
        iconName: 'warning'
        contentItem: ColumnLayout {
            spacing: 16
            Label { id: question }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                AppButton { text: '取消'; onClicked: confirmDialog.close() }
                AppButton { iconName: 'delete'; text: '删除'; primary: true; onClicked: { confirmDialog.close(); confirmDialog.action() } }
            }
        }
    }
    AppDialog {
        id: unsavedDialog
        title: '未保存的修改'
        iconName: 'save'
        contentItem: ColumnLayout {
            spacing: 16
            Label { text: '当前工程有未保存的修改' }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                AppButton { iconName: 'save'; text: '保存'; primary: true; onClicked: { unsavedDialog.close(); if(editor.save()) window.pendingAction() } }
                AppButton { iconName: 'delete'; text: '放弃修改'; onClicked: { unsavedDialog.close(); editor.modified = false; window.pendingAction() } }
                AppButton { iconName: 'close'; text: '取消'; onClicked: unsavedDialog.close() }
            }
        }
    }

    FileDialog {
        id: openDialog
        nameFilters: ['工程 (*.apc)', 'All files (*)']
        currentFolder: StandardPaths.writableLocation(StandardPaths.DesktopLocation)
        onAccepted: window.openPath(System.localPath(selectedFile))
    }
    FileDialog {
        id: newDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: 'apc'
        nameFilters: ['工程 (*.apc)']
        currentFolder: StandardPaths.writableLocation(StandardPaths.DesktopLocation)
        onAccepted: window.createPath(System.localPath(selectedFile))
    }
    FileDialog {
        id: saveAsDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: 'apc'
        nameFilters: ['工程 (*.apc)']
        onAccepted: {
            window.saveAs(System.localPath(selectedFile))
        }
    }
}
