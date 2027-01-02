import QtQuick
import App.Native 1.0
import "../page"
import "../shared"
import "../shared/Registry.js" as Registry
import "../shared/Schema.js" as Schema

//编辑器状态和操作; 所有修改只在内存中, save() 时一起写入工程
Item {
    id: editor

    property Item host                  //页面的父控件
    property var pages: []
    property var current: null
    property var selection: []
    property string tool: ''            //空串为选择工具
    property int snap: 10
    property bool modified: false
    property var clipboard: []
    property int revision: 0            //属性面板据此刷新
    property rect band: Qt.rect(0, 0, 0, 0)
    readonly property url frameUrl: 'qrc:/editor/EditFrame.qml'

    signal message(string text)
    signal contextMenuRequested()

    Component {
        id: pageComponent
        PageView {}
    }

    //---- 撤销/重做: 每次修改停顿后记录一份所有窗口和配置的内容 ----
    property var undoStack: []
    property var redoStack: []
    property var state: null            //{current, pages: [JSON], config}
    property var savedState: null
    readonly property bool canUndo: undoStack.length > 0 || recorder.running
    readonly property bool canRedo: redoStack.length > 0

    Connections {
        target: Project
        function onEdited() { editor.touch() }
    }
    Timer { id: recorder; interval: 300; onTriggered: editor.record() }

    function capture() {
        return {current: pages.indexOf(current), pages: pages.map(function(p) { return JSON.stringify(p.save()) }), config: Project.config}
    }
    function same(a, b) { return a.config === b.config && a.pages.join() === b.pages.join() }
    function resetUndo() {
        recorder.stop()
        undoStack = []
        redoStack = []
        state = capture()
    }
    //独立操作开始前调用, 不和上一步合并
    function step() {
        forceActiveFocus()      //先提交正在输入的内容
        if(recorder.running) record()
    }
    function record() {
        recorder.stop()
        var next = capture()
        if(state && same(next, state)) return
        undoStack = undoStack.concat([state]).slice(-50)
        redoStack = []
        state = next
    }
    function undo() {
        forceActiveFocus()
        record()
        if(!undoStack.length) return
        redoStack = redoStack.concat([state])
        var target = undoStack[undoStack.length - 1]
        undoStack = undoStack.slice(0, -1)
        restoreState(target)
    }
    function redo() {
        forceActiveFocus()
        record()
        if(!redoStack.length) return
        undoStack = undoStack.concat([state])
        var target = redoStack[redoStack.length - 1]
        redoStack = redoStack.slice(0, -1)
        restoreState(target)
    }
    //内容没变的窗口直接保留
    function restoreState(target) {
        setSelection([])
        var old = pages.slice(), texts = state.pages.slice()
        var shown = current
        var next = target.pages.map(function(text) {
            var index = texts.indexOf(text)
            if(index < 0) return createPage(JSON.parse(text))
            texts[index] = null
            return old[index]
        })
        old.forEach(function(page) { if(next.indexOf(page) < 0) destroyPage(page) })
        current = next.indexOf(shown) >= 0 ? shown : null
        pages = next
        state = target
        Project.config = target.config
        show(current || next[Math.max(0, target.current)] || next[0] || null)
        modified = !same(target, savedState)
        revision++
    }

    function touch() {
        modified = true
        recorder.restart()
    }
    function createPage(data) {
        var page = pageComponent.createObject(host, {editor: editor, visible: false})
        page.load(data)
        return page
    }
    function destroyPage(page) {
        page.visible = false
        page.destroy()
    }
    function reload() {
        setSelection([])
        current = null
        pages.forEach(destroyPage)
        Project.load()
        pages = Project.readStored('page').map(createPage)
        show(pages[0] || null)
        modified = false
        resetUndo()
        savedState = state
    }
    function save() {
        if(!Project.isOpen) return false
        var ok = Project.save(pages.map(function(p) { return p.save() }))
        if(ok) {
            Store.snapshot()
            modified = false
            record()
            savedState = state
        }
        message(ok ? '保存成功' : '保存失败')
        return ok
    }

    //---- 窗口 ----
    function pageNames() { return pages.map(function(p) { return p.pageName }) }
    function show(page) {
        if(page === current) return
        forceActiveFocus()      //先让属性面板把输入提交给原对象
        setSelection([])
        if(current) current.visible = false
        current = page
        if(page) page.visible = true
        revision++
    }
    function addPage(data) {
        step()
        var page = createPage(data || {pageInfo: {pageName: Project.uniqueName('窗口', pageNames())}})
        pages = pages.concat([page])
        show(page)
        touch()
        return page
    }
    function copyPage(page) {
        var data = page.save()
        data.pageInfo.pageName = Project.uniqueName(page.pageName, pageNames())
        return addPage(data)
    }
    function removePage(page) {
        var index = pages.indexOf(page)
        if(index < 0) return
        step()
        if(page === current) show(pages[index + 1] || pages[index - 1] || null)
        pages = pages.filter(function(p) { return p !== page })
        destroyPage(page)
        touch()
    }

    //---- 选择 ----
    function setSelection(items) {
        forceActiveFocus()
        if(current) current.controls.forEach(function(c) { c.selected = items.indexOf(c) >= 0 })
        selection = items.slice()
        revision++
    }
    function toggle(item) {
        setSelection(item.selected ? selection.filter(function(c) { return c !== item }) : selection.concat([item]))
    }
    function selectAll() { if(current) setSelection(current.controls) }

    //---- 画布 ----
    property point drawStart
    property bool drawing: false
    property bool additive: false

    function snapped(v) { return snap > 0 ? Math.round(v / snap) * snap : Math.round(v) }
    function rectOf(a, b) { return Qt.rect(Math.min(a.x, b.x), Math.min(a.y, b.y), Math.abs(a.x - b.x), Math.abs(a.y - b.y)) }

    function beginDraw(point, modifiers) {
        forceActiveFocus()      //让属性面板提交正在输入的内容
        additive = (modifiers & Qt.ControlModifier) !== 0
        if(!additive) setSelection([])
        drawStart = point
        drawing = true
    }
    function moveDraw(point) { if(drawing) band = rectOf(drawStart, point) }
    function endDraw(point) {
        if(!drawing) return
        drawing = false
        var rect = rectOf(drawStart, point)
        band = Qt.rect(0, 0, 0, 0)
        if(rect.width < 10 || rect.height < 10) return
        if(tool !== '') {
            addControl({type: tool, x: snapped(rect.x), y: snapped(rect.y), width: Math.max(10, snapped(rect.width)), height: Math.max(10, snapped(rect.height))})
        } else {
            var hit = current.controls.filter(function(c) {
                return c.x < rect.x + rect.width && c.x + c.width > rect.x && c.y < rect.y + rect.height && c.y + c.height > rect.y
            })
            setSelection(additive ? selection.concat(hit.filter(function(c) { return !c.selected })) : hit)
        }
    }
    function addControl(data) {
        if(!current) return null
        step()
        var size = Registry.get(data.type).size
        var item = current.add(Object.assign({x: 20, y: 20, width: size[0], height: size[1]}, data))
        setSelection([item])
        touch()
        return item
    }

    property var origins: []
    function beginDrag() {
        step()
        origins = selection.map(function(c) { return Qt.point(c.x, c.y) })
    }
    function drag(dx, dy) {
        selection.forEach(function(c, i) {
            c.x = snapped(origins[i].x + dx)
            c.y = snapped(origins[i].y + dy)
        })
    }
    function changed() {
        touch()
        revision++
    }

    //---- 编辑操作 ----
    function nudge(dx, dy) {
        if(!selection.length) return
        selection.forEach(function(c) { c.x += dx; c.y += dy })
        changed()
    }
    function deleteSelection() {
        if(!selection.length) return
        step()
        var items = selection
        setSelection([])
        current.remove(items)
        touch()
    }
    function copy() {
        if(selection.length) clipboard = selection.map(function(c) { return c.save() })
    }
    function paste() {
        if(!current || !clipboard.length) return
        step()
        var items = clipboard.map(function(data) {
            return current.add(Object.assign({}, data, {x: data.x + 10, y: data.y + 10}))
        })
        //连续粘贴时逐次错开
        clipboard = items.map(function(c) { return c.save() })
        setSelection(items)
        touch()
    }
    function align(type) {
        var items = selection.slice()
        if(items.length < 2) return
        step()
        var left = Math.min.apply(null, items.map(function(c) { return c.x }))
        var top = Math.min.apply(null, items.map(function(c) { return c.y }))
        var right = Math.max.apply(null, items.map(function(c) { return c.x + c.width }))
        var bottom = Math.max.apply(null, items.map(function(c) { return c.y + c.height }))
        if(type === 'left') items.forEach(function(c) { c.x = left })
        if(type === 'right') items.forEach(function(c) { c.x = right - c.width })
        if(type === 'top') items.forEach(function(c) { c.y = top })
        if(type === 'bottom') items.forEach(function(c) { c.y = bottom - c.height })
        if(type === 'horizontal') distribute(items, 'x', 'width', left, right)
        if(type === 'vertical') distribute(items, 'y', 'height', top, bottom)
        changed()
    }
    function distribute(items, pos, size, from, to) {
        if(items.length < 3) return
        items.sort(function(a, b) { return a[pos] - b[pos] })
        var used = items.reduce(function(sum, c) { return sum + c[size] }, 0)
        var gap = (to - from - used) / (items.length - 1), at = from
        items.forEach(function(c) { c[pos] = at; at += c[size] + gap })
    }
    function orderLayer(toFront) {
        if(!selection.length) return
        step()
        var levels = current.controls.map(function(c) { return c.z })
        var z = toFront ? Math.max.apply(null, levels) + 1 : Math.min.apply(null, levels) - 1
        selection.forEach(function(c) { c.z = z })
        changed()
    }

    //---- 属性面板 ----
    function setProperty(key, value) {
        if(!current) return
        if(selection.length) selection.forEach(function(c) { setControlProperty(c, key, value) })
        else setPageProperty(current, key, value)
        touch()
    }
    function setPageProperty(page, key, value) {
        if(key === 'pageName') {
            var error = Project.nameError(value, page.pageName, pageNames())
            if(error !== '') {
                message(error)
                revision++
            } else {
                renameTarget(page.pageName, value)
                page.pageName = value
                pages = pages.slice()
            }
        } else if(key === 'permission') {
            page.permission = Schema.permissions.indexOf(value)
        } else if(key === 'backgroundImage') {
            page.backgroundImage = value
            revision++
        } else if(typeof page[key] === 'number') {
            var n = parseFloat(value)
            if(isNaN(n)) return
            page[key] = key === 'windowWidth' || key === 'windowHeight' ? Math.max(50, n)
                      : key === 'refreshInterval' ? Math.max(50, Math.min(60000, n)) : n
        } else {
            page[key] = value
        }
    }
    function setControlProperty(control, key, value) {
        if(Schema.bindingKeys.indexOf(key) >= 0) {
            var binding = Object.assign({}, control.binding)
            binding[key] = key === 'permission' ? Schema.permissions.indexOf(value) : value
            control.binding = binding
        } else if(key === 'imageSource' || key === 'badImage') {
            control[key] = value
            revision++
        } else if(Array.isArray(control[key])) {
            control[key] = JSON.parse(value)
            revision++
        } else if(typeof control[key] === 'boolean') {
            control[key] = value === 'true'
        } else if(typeof control[key] === 'number') {
            var n = parseFloat(value)
            if(isNaN(n)) return
            if(key === 'width' || key === 'height') n = Math.max(10, n)
            if(key === 'opacity') n = Math.max(0, Math.min(1, n))
            control[key] = n
        } else {
            control[key] = value
        }
    }
    //窗口改名后同步按钮的跳转目标
    function renameTarget(from, to) {
        pages.forEach(function(page) {
            page.controls.forEach(function(c) {
                if(c.binding.targetPage === from) c.binding = Object.assign({}, c.binding, {targetPage: to})
            })
        })
    }
    //变量改名后同步控件绑定 (表达式和脚本里的名称不处理)
    function renameTags(renamed) {
        pages.forEach(function(page) {
            page.controls.forEach(function(c) {
                if(renamed.hasOwnProperty(c.binding.showTag)) c.binding = Object.assign({}, c.binding, {showTag: renamed[c.binding.showTag]})
                if(!c.binding.tag) return
                var tag = c.binding.tag.split(/[;；,，]/).map(function(t) {
                    var name = t.trim()
                    return renamed.hasOwnProperty(name) ? renamed[name] : name
                }).join(';')
                if(tag !== c.binding.tag) c.binding = Object.assign({}, c.binding, {tag: tag})
            })
        })
        changed()
    }
    function boundTags() {
        var used = Object.create(null)
        pages.forEach(function(page) {
            page.controls.forEach(function(c) {
                var names = (c.binding.tag || '').split(/[;；,，]/).concat(c.binding.showTag || '')
                names.forEach(function(name) { if(name.trim()) used[name.trim()] = true })
            })
        })
        return used
    }
}
