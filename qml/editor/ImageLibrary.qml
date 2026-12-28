import QtQuick 2.14
import Qt.labs.platform 1.1
import QtQuick.Controls 2.14
import QtQuick.Layouts 1.14
import App.Native 1.0
import "../shared"
import "../components"

//工程图库: 导入, 分类, 改名, 删除; pick() 打开时用于选择图片
AppDialog {
    id: root
    title: callback ? '选择图片' : '图库'
    iconName: 'image'
    width: Math.min(820, parent ? parent.width - 40 : 820)
    height: Math.min(600, parent ? parent.height - 40 : 600)

    property var editor
    property var callback: null
    property string selected: ''        //图片的 asset 地址
    property string note
    readonly property var images: Project.config.image
    readonly property var groups: {
        var names = ['全部']
        images.forEach(function(i) { if(i.group && names.indexOf(i.group) < 0) names.push(i.group) })
        return names
    }
    readonly property var current: images.filter(function(i) { return i.source === selected })[0] || null
    readonly property var filtered: {
        var group = filter.currentIndex > 0 ? filter.currentText : '', needle = search.text.toLowerCase()
        return images.filter(function(i) {
            return (!group || i.group === group) && (!needle || i.name.toLowerCase().indexOf(needle) >= 0)
        })
    }

    function manage() { show('', null) }
    function pick(source, done) { show(source, done) }
    function show(source, done) {
        callback = done
        selected = source || ''
        note = ''
        search.text = ''
        filter.currentIndex = 0
        open()
    }
    function accept() {
        if(callback && selected) {
            editor.step()       //换图单独记为一步撤销
            callback(selected)
        }
        close()
    }

    //同名时追加序号
    function freeName(base, used) {
        var name = base
        for(var i = 2; used[name]; i++) name = base + ' ' + i
        return name
    }
    //内容相同的图片只保留一份. 返回新增数量
    function importUrls(urls, group) {
        var rows = Project.readAll('image'), used = Object.create(null), known = Object.create(null), added = 0
        rows.forEach(function(r) { used[r.name] = true; known[r.source] = true })
        for(var i = 0; i < urls.length; i++) {
            var url = String(urls[i])
            var source = Store.importImage(url)
            if(source.indexOf('asset:') !== 0) continue
            selected = source
            if(known[source]) continue
            var parts = decodeURIComponent(url).split('/')
            var name = freeName(parts[parts.length - 1].replace(/\.[^.]*$/, ''), used)
            used[name] = known[source] = true
            rows.push({name: name, group: group !== undefined ? group : parts[parts.length - 2], source: source})
            added++
        }
        if(added) {
            editor.step()
            Project.writeAll('image', rows)
        }
        note = added ? '已导入 ' + added + ' 张' : '没有新的图片'
        return added
    }
    function importFolder(folder) { return importUrls(System.imageFiles(folder)) }

    function rename(name) {
        var old = current
        if(!old || name === old.name) return
        if(name.trim() === '' || images.some(function(i) { return i.name === name })) {
            note = name.trim() === '' ? '名称不能为空' : '名称已被使用'
            nameField.text = old.name
            return
        }
        editor.step()
        Project.writeAll('image', Project.readAll('image').map(function(i) {
            return i.name === old.name ? Object.assign(i, {name: name}) : i
        }))
    }
    //只从图库移除, 画面里已经使用的图片不受影响
    function remove() {
        if(!current) return
        editor.step()
        var name = current.name
        Project.writeAll('image', Project.readAll('image').filter(function(i) { return i.name !== name }))
        selected = ''
    }

    contentItem: ColumnLayout {
        spacing: 8
        RowLayout {
            AppButton { iconName: 'import'; text: '导入图片'; primary: true; onClicked: fileDialog.open() }
            AppButton { iconName: 'folder'; text: '导入文件夹'; onClicked: folderDialog.open() }
            Item { Layout.fillWidth: true }
            AppComboBox { id: filter; model: root.groups; Layout.preferredWidth: 150 }
            AppField { id: search; placeholderText: '搜索名称'; Layout.preferredWidth: 180 }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: Theme.header
            border.color: Theme.border
            radius: Theme.radius
            GridView {
                anchors.fill: parent
                anchors.margins: 6
                clip: true
                cellWidth: 126
                cellHeight: 134
                model: root.filtered
                ScrollBar.vertical: ScrollBar {}
                delegate: Item {
                    width: 126
                    height: 134
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 3
                        radius: Theme.radius
                        color: root.selected === modelData.source ? Theme.selected : hover.containsMouse ? Theme.hover : Theme.panel
                        border.color: root.selected === modelData.source ? Theme.accent : Theme.border
                        Image {
                            x: 10; y: 8; width: 100; height: 90
                            fillMode: Image.PreserveAspectFit
                            sourceSize.width: 100
                            sourceSize.height: 90
                            source: Store.imageUrl(modelData.source)
                        }
                        Label {
                            x: 4; y: 104; width: parent.width - 8
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideMiddle
                            text: modelData.name
                            font.pixelSize: Theme.smallSize
                        }
                        MouseArea {
                            id: hover
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: root.selected = modelData.source
                            onDoubleClicked: { root.selected = modelData.source; if(root.callback) root.accept() }
                        }
                    }
                }
            }
            Label {
                anchors.centerIn: parent
                visible: root.filtered.length === 0
                color: Theme.dim
                text: root.images.length ? '没有符合条件的图片' : '图库是空的, 点击"导入图片"或"导入文件夹"'
            }
        }
        RowLayout {
            AppField {
                id: nameField
                Layout.preferredWidth: 200
                enabled: root.current !== null
                text: root.current ? root.current.name : ''
                onEditingFinished: root.rename(text)
            }
            AppButton { iconName: 'delete'; text: '移出图库'; enabled: root.current !== null; onClicked: root.remove() }
            Label { Layout.fillWidth: true; text: root.note; color: Theme.dim; elide: Text.ElideRight }
            AppButton { iconName: 'close'; text: root.callback ? '取消' : '关闭'; onClicked: root.close() }
            AppButton { visible: root.callback !== null; iconName: 'check'; text: '确定'; primary: true; enabled: root.selected !== ''; onClicked: root.accept() }
        }
    }

    FileDialog {
        id: fileDialog
        fileMode: FileDialog.OpenFiles
        nameFilters: ['图片 (*.png *.jpg *.jpeg *.bmp *.gif *.svg)', 'All files (*)']
        onAccepted: root.importUrls(files)
    }
    FolderDialog {
        id: folderDialog
        onAccepted: root.importFolder(folder)
    }
}
