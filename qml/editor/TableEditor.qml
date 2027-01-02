import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import App.Native 1.0
import "../shared"
import "../shared/Csv.js" as Csv
import "../shared/Schema.js" as Schema
import "../components"

//变量/报警/用户 共用的表格编辑器: 左侧分组, 中间表格, 右侧详情. 可多选后批量修改
AppDialog {
    id: root
    width: Math.min(1180, parent ? parent.width - 40 : 1180)
    height: Math.min(720, parent ? parent.height - 40 : 720)
    padding: 0

    property var fields: []
    property var columns: []
    property var rows: []
    property var validate: function(rows) { return '' }
    property var apply: function(rows) {}
    property string noun: '名称'
    property bool csv: false
    property int detailWidth: 320
    property bool grouped: false
    property string group: ''           //空串为全部
    property var selection: []          //选中的行号
    property int anchor: -1
    property int revision: 0
    readonly property var visibleRows: filtered(search.text, group, revision)
    readonly property var groups: grouped ? groupTree(revision) : []

    function edit(options) {
        title = options.title
        iconName = options.icon
        noun = options.noun
        csv = !!options.csv
        detailWidth = options.detailWidth || 320
        validate = options.validate
        apply = options.apply
        columns = options.columns
        fields = options.fields
        grouped = fields.some(function(f) { return f.key === 'group' })
        rows = options.rows.map(function(r) { return Object.assign({}, r, {_orig: r.name}) })
        group = ''
        search.text = ''
        status.show('')
        revision++
        select(rows.length ? [0] : [])
        open()
    }

    //选中指定名称的行并滚动到可见
    function locate(name) {
        var index = rows.findIndex(function(r) { return r.name === name })
        if(index < 0) return
        select([index])
        Qt.callLater(function() { table.positionViewAtIndex(visibleRows.indexOf(index), ListView.Center) })
    }

    //---- 分组与过滤 ----
    function groupTree(revision) {
        var counts = Object.create(null)
        rows.forEach(function(row) {
            var parts = (row.group || '').split('/').filter(function(p) { return p !== '' })
            for(var i = 1; i <= parts.length; i++) {
                var path = parts.slice(0, i).join('/')
                counts[path] = (counts[path] || 0) + 1
            }
        })
        var list = Object.keys(counts).sort().map(function(path) {
            var parts = path.split('/')
            return {path: path, name: parts[parts.length - 1], depth: parts.length, count: counts[path]}
        })
        return [{path: '', name: '全部', depth: 0, count: rows.length}].concat(list)
    }
    function filtered(text, group, revision) {
        var result = [], needle = text.toLowerCase()
        for(var i = 0; i < rows.length; i++) {
            var row = rows[i], path = row.group || ''
            if(group && path !== group && path.indexOf(group + '/') !== 0) continue
            if(needle && ['name', 'description', 'device', 'tag', 'message', 'conditions', 'actions'].every(function(key) {
                return String(row[key] || '').toLowerCase().indexOf(needle) < 0 })) continue
            result.push(i)
        }
        return result
    }
    function cell(row, column) {
        if(column.needs && !row[column.needs]) return ''
        if(column.text) return column.text(row)
        var value = row[column.key]
        return value === undefined || value === '' ? column.empty || '' : String(value)
    }
    function columnWidth(column, total) {
        var fixed = 0, fills = 0
        columns.forEach(function(c) { fixed += c.width; if(c.fill) fills++ })
        return column.width + (column.fill ? Math.max(0, total - fixed) / fills : 0)
    }

    //---- 选择 ----
    function select(indexes) {
        root.contentItem.forceActiveFocus()     //先提交正在输入的内容
        selection = indexes
        if(indexes.length === 1) anchor = indexes[0]
        var first = indexes.length ? rows[indexes[0]] : {}
        var mixed = {}
        if(indexes.length > 1) {
            fields.forEach(function(f) {
                if(f.key && indexes.some(function(i) { return String(rows[i][f.key]) !== String(first[f.key]) })) mixed[f.key] = true
            })
        }
        form.locked = indexes.length > 1 ? ['name', 'password'] : []
        form.load(Object.assign({}, first), mixed)
    }
    function click(index, modifiers) {
        if(modifiers & Qt.ControlModifier) {
            var at = selection.indexOf(index)
            select(at < 0 ? selection.concat([index]) : selection.filter(function(i) { return i !== index }))
        } else if((modifiers & Qt.ShiftModifier) && visibleRows.indexOf(anchor) >= 0) {
            var a = visibleRows.indexOf(anchor), b = visibleRows.indexOf(index), keep = anchor
            select(visibleRows.slice(Math.min(a, b), Math.max(a, b) + 1))
            anchor = keep
        } else {
            select([index])
        }
    }

    //---- 编辑 ----
    function blank() {
        var row = {}
        fields.forEach(function(f) { if(f.key) row[f.key] = f.def !== undefined ? f.def : '' })
        return row
    }
    function append(source) {
        var row = Object.assign(blank(), source || {group: group})
        delete row._orig
        delete row.password
        var used = Object.create(null)
        rows.forEach(function(r) { used[r.name] = true })
        var base = row.name || noun, n = 1
        while(used[base + n]) n++
        row.name = base + n
        rows.push(row)
        return rows.length - 1
    }
    function add(source) {
        var index = append(source)
        revision++
        select([index])
        table.positionViewAtEnd()
    }
    function copySelection() {
        var added = selection.map(function(i) { return append(rows[i]) })
        revision++
        select(added)
        table.positionViewAtEnd()
    }
    function removeSelection() {
        var gone = Object.create(null)
        selection.forEach(function(i) { gone[i] = true })
        rows = rows.filter(function(row, i) { return !gone[i] })
        revision++
        select([])
    }
    function setValue(key, value) {
        if(key === 'name') renameInFormulas(selection[0], value)
        selection.forEach(function(i) { rows[i][key] = value })
        revision++
    }
    //改名时同步其他行公式里的引用
    function renameInFormulas(index, name) {
        var from = rows[index].name
        if(!from || !name || rows.some(function(r) { return r.name === name })) return
        rows.forEach(function(r) {
            ;['readExpr', 'writeExpr'].forEach(function(key) {
                if(r[key]) r[key] = Schema.renameInFormula(r[key], from, name)
            })
        })
    }

    function exportCsv(url) {
        var used = fields.filter(function(f) { return f.key })
        var data = [used.map(function(f) { return f.label })]
        rows.forEach(function(row) { data.push(used.map(function(f) { return row[f.key] })) })
        return System.writeText(url, Csv.encode(data))
    }
    //同名行覆盖, 其余追加. 返回导入条数
    function importCsv(url) {
        var data = Csv.decode(System.readText(url))
        if(data.length < 2) return 0
        var header = data[0].map(function(title) {
            return fields.filter(function(f) { return f.key && (f.label === title.trim() || f.key === title.trim()) })[0]
        })
        if(!header.some(function(f) { return f && f.key === 'name' })) return 0
        var byName = Object.create(null), count = 0
        rows.forEach(function(row) { byName[row.name] = row })
        for(var i = 1; i < data.length; i++) {
            var values = {}
            header.forEach(function(f, c) { if(f && data[i][c] !== undefined) values[f.key] = data[i][c] })
            if(!values.name) continue
            if(byName[values.name]) {
                Object.assign(byName[values.name], values)
            } else {
                byName[values.name] = Object.assign(blank(), values)
                rows.push(byName[values.name])
            }
            count++
        }
        revision++
        select([])
        return count
    }
    function submit() {
        root.contentItem.forceActiveFocus()
        var error = validate(rows)
        if(error !== '') return status.show(error, true)
        apply(rows)
        close()
    }

    contentItem: Item {
        //工具栏
        Item {
            id: bar
            width: parent.width
            height: 44
            Row {
                x: 12
                anchors.verticalCenter: parent.verticalCenter
                spacing: 6
                AppButton { iconName: 'add'; text: '新增'; primary: true; onClicked: root.add() }
                AppButton { iconName: 'copy'; text: '复制'; enabled: root.selection.length > 0; onClicked: root.copySelection() }
                AppButton { iconName: 'delete'; text: '删除'; enabled: root.selection.length > 0; onClicked: root.removeSelection() }
                Item { width: 8; height: 1 }
                AppButton { visible: root.csv; iconName: 'import'; text: '导入 CSV'; onClicked: importDialog.open() }
                AppButton { visible: root.csv; iconName: 'export'; text: '导出 CSV'; onClicked: exportDialog.open() }
            }
            AppField {
                id: search
                anchors.right: parent.right
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                width: 240
                leftPadding: 30
                placeholderText: '搜索名称, 描述, 设备'
                Icon { x: 8; anchors.verticalCenter: parent.verticalCenter; size: 15; symbol: 'search'; color: Theme.dim }
            }
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
        }

        //分组树
        Rectangle {
            id: tree
            anchors.top: bar.bottom
            anchors.bottom: bottomBar.top
            width: root.grouped ? 170 : 0
            visible: root.grouped
            color: Theme.header
            ListView {
                anchors.fill: parent
                anchors.topMargin: 6
                clip: true
                model: root.groups
                delegate: Rectangle {
                    readonly property bool current: root.group === modelData.path
                    width: parent ? parent.width : 0
                    height: 30
                    color: current ? Theme.selected : treeHover.hovered ? Theme.hover : 'transparent'
                    Rectangle { width: 3; height: parent.height; color: Theme.accent; visible: parent.current }
                    HoverHandler { id: treeHover }
                    MouseArea { anchors.fill: parent; onClicked: { root.group = modelData.path; root.select([]) } }
                    Icon { id: folder; x: 10 + modelData.depth * 12; anchors.verticalCenter: parent.verticalCenter; size: 15; symbol: modelData.path ? 'folder' : root.iconName; color: parent.current ? Theme.accent : Theme.dim }
                    Label { anchors.left: folder.right; anchors.leftMargin: 6; anchors.right: count.left; anchors.verticalCenter: parent.verticalCenter; text: modelData.name; elide: Text.ElideRight }
                    Label { id: count; anchors.right: parent.right; anchors.rightMargin: 10; anchors.verticalCenter: parent.verticalCenter; text: modelData.count; color: Theme.dim; font.pixelSize: 11 }
                }
            }
            Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.border }
        }

        //表格
        Item {
            id: center
            anchors.left: tree.right
            anchors.right: detail.left
            anchors.top: bar.bottom
            anchors.bottom: bottomBar.top
            clip: true

            Rectangle {
                id: head
                width: parent.width
                height: 30
                color: Theme.header
                Row {
                    Repeater {
                        model: root.columns
                        Label {
                            width: root.columnWidth(modelData, center.width)
                            height: 30
                            leftPadding: 10
                            verticalAlignment: Text.AlignVCenter
                            text: modelData.label
                            color: Theme.dim
                            font.pixelSize: Theme.smallSize
                            font.bold: true
                        }
                    }
                }
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
            }
            ListView {
                id: table
                anchors.top: head.bottom
                anchors.bottom: parent.bottom
                width: parent.width
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: root.visibleRows
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    id: entry
                    readonly property int rowIndex: modelData
                    readonly property var row: root.revision >= 0 ? root.rows[modelData] : null
                    readonly property bool selected: root.selection.indexOf(modelData) >= 0
                    width: center.width
                    height: 30
                    color: selected ? Theme.selected : rowMouse.containsMouse ? Theme.hover : index % 2 ? '#f6f8fa' : Theme.field
                    MouseArea { id: rowMouse; anchors.fill: parent; hoverEnabled: true; onClicked: root.click(entry.rowIndex, mouse.modifiers) }
                    Row {
                        Repeater {
                            model: root.columns
                            Label {
                                width: root.columnWidth(modelData, center.width)
                                height: 30
                                leftPadding: 10
                                rightPadding: 4
                                verticalAlignment: Text.AlignVCenter
                                elide: Text.ElideRight
                                text: root.revision >= 0 && entry.row ? root.cell(entry.row, modelData) : ''
                                color: modelData.key === 'level' ? Theme.levelColor(text) : modelData.key === 'name' ? Theme.text : '#4b5563'
                                font.bold: modelData.key === 'level'
                            }
                        }
                    }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: '#e2e7ee' }
                }
            }
            Column {
                anchors.centerIn: parent
                visible: root.visibleRows.length === 0
                spacing: 10
                Icon { anchors.horizontalCenter: parent.horizontalCenter; size: 44; symbol: root.iconName; color: Theme.off }
                Label { text: root.rows.length ? '没有符合条件的' + root.noun : '还没有' + root.noun + ', 点击"新增"或导入 CSV'; color: Theme.dim }
            }
        }

        //详情
        Rectangle {
            id: detail
            anchors.right: parent.right
            anchors.top: bar.bottom
            anchors.bottom: bottomBar.top
            width: root.detailWidth
            color: Theme.panel
            Rectangle { width: 1; height: parent.height; color: Theme.border }
            Label {
                id: detailTitle
                x: 14
                width: parent.width - 28
                height: 32
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                font.bold: true
                text: root.selection.length > 1 ? '批量修改 ' + root.selection.length + ' 项'
                    : root.selection.length && root.revision >= 0 && root.rows[root.selection[0]] ? root.rows[root.selection[0]].name : ''
            }
            FormView {
                id: form
                anchors.fill: parent
                anchors.topMargin: 32
                anchors.leftMargin: 14
                anchors.rightMargin: 4
                visible: root.selection.length > 0
                live: true
                fields: root.fields
                onEdited: root.setValue(key, value)
            }
            Label {
                anchors.centerIn: parent
                visible: root.selection.length === 0
                horizontalAlignment: Text.AlignHCenter
                text: '选择一行进行编辑\nCtrl / Shift 可多选批量修改'
                color: Theme.dim
            }
        }

        //底栏
        Rectangle {
            id: bottomBar
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: 1
            height: 48
            color: Theme.header
            Rectangle { width: parent.width; height: 1; color: Theme.border }
            Label {
                id: status
                property bool failed: false
                property string note
                function show(text, error) { note = text; failed = !!error }
                x: 14
                width: parent.width - 220
                anchors.verticalCenter: parent.verticalCenter
                elide: Text.ElideRight
                color: failed ? Theme.fault : Theme.dim
                text: note || '共 ' + (root.revision >= 0 ? root.rows.length : 0) + ' 项, 显示 ' + root.visibleRows.length + ' 项, 已选 ' + root.selection.length + ' 项'
            }
            Row {
                anchors.right: parent.right
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8
                AppButton { text: '取消'; onClicked: root.close() }
                AppButton { iconName: 'check'; text: '确定'; primary: true; onClicked: root.submit() }
            }
        }
    }

    FileDialog {
        id: importDialog
        nameFilters: ['CSV (*.csv)']
        onAccepted: {
            var count = root.importCsv(selectedFile)
            status.show(count ? '已导入 ' + count + ' 条, 保存后生效' : '没有可导入的内容, 首行需要有"名称"列', !count)
        }
    }
    FileDialog {
        id: exportDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: 'csv'
        nameFilters: ['CSV (*.csv)']
        onAccepted: {
            var ok = root.exportCsv(selectedFile)
            status.show(ok ? '导出完成' : '导出失败', !ok)
        }
    }
}
