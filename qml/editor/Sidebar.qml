import QtQuick
import QtQuick.Controls
import "../shared"
import "../shared/Registry.js" as Registry
import "../shared/Schema.js" as Schema
import "../components"

//左侧面板: 窗口, 设备, 变量, 报警, 任务, 控件, 由边缘标签决定显示哪一个
Item {
    id: root
    property var editor
    property string tab         //windows, devices, tags, alarms, tasks, library
    readonly property var devices: Project.isOpen ? Project.deviceNames() : []
    signal editDevice(string name)
    signal deleteDevice(string name)
    signal editTags(string name)    //空串: 不指定变量
    signal addRow(string kind)      //kind: alarm, task
    signal editRow(string kind, string name)
    signal deleteRow(string kind, string name)

    readonly property var tags: Project.config.tag
    //单选控件当前绑定的变量
    readonly property string boundTag: editor.revision >= 0 && editor.selection.length === 1 && editor.selection[0].binding.tag || ''
    function bindTag(name) {
        if(!editor.selection.length) return
        editor.step()
        editor.setProperty('tag', name)
        editor.revision++       //让属性面板重新读取
    }

    function copyDevice(name) {
        editor.step()
        var copy = Project.readDevice(name)
        copy.deviceName = Project.uniqueName(name, devices)
        Project.writeDevice('', copy)
    }
    function copyRow(kind, name) {
        editor.step()
        var rows = Project.readAll(kind)
        var copy = Object.assign({}, rows.filter(function(r) { return r.name === name })[0])
        copy.name = Project.uniqueName(name, rows.map(function(r) { return r.name }))
        Project.writeAll(kind, rows.concat([copy]))
    }
    function summary(row) {
        if(row.actions !== undefined) return Schema.conditionText(row)
        return row.type === '状态' ? row.tag + ' 状态' : row.tag + ' ' + row.type + ' ' + row.limit
    }

    Panel {
        title: '窗口'
        iconName: 'window'
        anchors.fill: parent
        visible: root.tab === 'windows'
        tools: ToolBtn { iconName: 'add'; tip: '新建窗口'; enabled: Project.isOpen; implicitHeight: 26; onClicked: editor.addPage() }

        ListView {
            anchors.fill: parent
            model: editor.pages
            ScrollBar.vertical: ScrollBar {}
            delegate: ListRow {
                width: parent ? parent.width : 0
                iconName: 'window'
                text: modelData.pageName
                selected: modelData === editor.current
                onClicked: editor.show(modelData)
                ToolBtn { iconName: 'copy'; tip: '复制窗口'; implicitHeight: 26; onClicked: editor.copyPage(modelData) }
                ToolBtn { iconName: 'delete'; tip: '删除窗口'; implicitHeight: 26; onClicked: editor.removePage(modelData) }
            }
        }
    }
    Panel {
        title: '设备 (Modbus)'
        iconName: 'device'
        anchors.fill: parent
        visible: root.tab === 'devices'
        tools: ToolBtn { iconName: 'add'; tip: '新建设备'; enabled: Project.isOpen; implicitHeight: 26; onClicked: root.editDevice('') }

        ListView {
            anchors.fill: parent
            model: root.devices
            ScrollBar.vertical: ScrollBar {}
            delegate: ListRow {
                width: parent ? parent.width : 0
                iconName: 'device'
                text: modelData
                onClicked: root.editDevice(modelData)
                ToolBtn { iconName: 'edit'; tip: '编辑设备'; implicitHeight: 26; onClicked: root.editDevice(modelData) }
                ToolBtn { iconName: 'copy'; tip: '复制设备'; implicitHeight: 26; onClicked: root.copyDevice(modelData) }
                ToolBtn { iconName: 'delete'; tip: '删除设备'; implicitHeight: 26; onClicked: root.deleteDevice(modelData) }
            }
        }
    }
    Panel {
        title: '变量'
        iconName: 'tag'
        anchors.fill: parent
        visible: root.tab === 'tags'
        tools: ToolBtn { iconName: 'edit'; tip: '变量管理'; enabled: Project.isOpen; implicitHeight: 26; onClicked: root.editTags('') }

        AppField { id: search; x: 6; y: 6; width: parent.width - 12; placeholderText: '搜索名称' }
        Label {
            id: hint
            x: 8
            anchors.top: search.bottom
            anchors.topMargin: 4
            width: parent.width - 16
            wrapMode: Text.Wrap
            color: Theme.dim
            font.pixelSize: Theme.smallSize
            text: root.tags.length === 0 ? '还没有变量, 点击右上角的编辑按钮添加' : '选中控件后单击变量即可绑定, 双击编辑变量'
        }
        //确认不是双击后才绑定, 否则双击编辑时会改掉选中控件的变量
        Timer {
            id: bindTimer
            property string name
            interval: Application.styleHints.mouseDoubleClickInterval
            onTriggered: root.bindTag(name)
        }
        ListView {
            anchors.fill: parent
            anchors.topMargin: hint.y + hint.height + 4
            clip: true
            model: root.tags.filter(function(t) { return t.name.toLowerCase().indexOf(search.text.toLowerCase()) >= 0 })
            ScrollBar.vertical: ScrollBar {}
            delegate: ListRow {
                width: parent ? parent.width : 0
                iconName: 'tag'
                text: modelData.name + (modelData.device ? '  (' + modelData.device + ' ' + modelData.address + ')' : '')
                selected: modelData.name === root.boundTag
                onClicked: { bindTimer.name = modelData.name; bindTimer.restart() }
                onDoubleClicked: { bindTimer.stop(); root.editTags(modelData.name) }
            }
        }
    }
    //报警和任务: 单击打开配置并定位
    Repeater {
        model: [{tab: 'alarms', kind: 'alarm', title: '报警', icon: 'bell'}, {tab: 'tasks', kind: 'task', title: '任务', icon: 'task'}]
        Panel {
            id: panel
            readonly property var entry: modelData
            readonly property var rows: Project.config[entry.kind]
            title: entry.title
            iconName: entry.icon
            anchors.fill: parent
            visible: root.tab === entry.tab
            tools: ToolBtn { iconName: 'add'; tip: '新建' + panel.entry.title; enabled: Project.isOpen; implicitHeight: 26; onClicked: root.addRow(panel.entry.kind) }

            Label {
                x: 8
                y: 8
                width: parent.width - 16
                visible: panel.rows.length === 0
                wrapMode: Text.Wrap
                color: Theme.dim
                font.pixelSize: Theme.smallSize
                text: '还没有' + panel.entry.title + ', 点击右上角的 + 添加'
            }
            ListView {
                anchors.fill: parent
                clip: true
                model: panel.rows
                ScrollBar.vertical: ScrollBar {}
                delegate: ListRow {
                    width: parent ? parent.width : 0
                    iconName: panel.entry.icon
                    text: modelData.name + '  (' + (modelData.state === '停用' ? '停用' : root.summary(modelData)) + ')'
                    onClicked: root.editRow(panel.entry.kind, modelData.name)
                    ToolBtn { iconName: 'copy'; tip: '复制' + panel.entry.title; implicitHeight: 26; onClicked: root.copyRow(panel.entry.kind, modelData.name) }
                    ToolBtn { iconName: 'delete'; tip: '删除' + panel.entry.title; implicitHeight: 26; onClicked: root.deleteRow(panel.entry.kind, modelData.name) }
                }
            }
        }
    }
    Panel {
        title: '控件库'
        iconName: 't-rect'
        anchors.fill: parent
        visible: root.tab === 'library'

        ScrollView {
            id: scroll
            anchors.fill: parent
            anchors.margins: 6
            contentWidth: availableWidth
            clip: true
            Column {
                id: column
                width: scroll.availableWidth
                spacing: 4
                ToolBtn {
                    width: parent.width
                    iconName: 'pointer'
                    text: '选择'
                    checked: editor.tool === ''
                    onClicked: editor.tool = ''
                }
                Repeater {
                    model: Registry.groups
                    Column {
                        width: column.width
                        spacing: 2
                        Label { text: modelData.title; color: Theme.dim; font.pixelSize: 12 }
                        Grid {
                            id: grid
                            columns: 4
                            Repeater {
                                model: modelData.types
                                ToolBtn {
                                    width: column.width / 4
                                    height: 46
                                    iconName: Registry.icons[modelData]
                                    text: modelData
                                    font.pixelSize: 11
                                    spacing: 2
                                    display: AbstractButton.TextUnderIcon
                                    checked: editor.tool === modelData
                                    onClicked: editor.tool = modelData
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
