import QtQuick
import "../shared"
import "../shared/Schema.js" as Schema
import "../shared/Registry.js" as Registry
import "../components"

//右侧属性面板: 未选中控件时显示窗口属性
Panel {
    id: root
    property var editor
    property alias picker: form.picker
    property string shape       //选中对象的类型组合, 变化时才重建表单
    readonly property var items: editor.selection

    iconName: !editor.current ? 'edit' : items.length === 0 ? 'window' : items.length === 1 ? Registry.icons[items[0].type] : 'copy'
    title: !editor.current ? '属性' : items.length === 0 ? '窗口属性' : items.length === 1 ? items[0].type + '属性' : '批量修改 ' + items.length + ' 个控件'

    function read(item, key) {
        var v = item && Schema.bindingKeys.indexOf(key) >= 0 ? item.binding[key] : (item || editor.current)[key]
        if(key === 'permission') return Schema.permissions[v || 0]
        if(key === 'writeMode') return v || '取反'
        if(Array.isArray(v)) return JSON.stringify(v)
        if(typeof v === 'number') return Math.round(v * 100) / 100
        return typeof v === 'object' && v !== null ? v.toString() : v
    }
    function load() {
        var values = {}, mixed = {}
        form.fields.forEach(function(f) {
            if(!f.key) return
            values[f.key] = read(items[0], f.key)
            if(items.some(function(item) { return read(item, f.key) !== values[f.key] })) mixed[f.key] = true
        })
        form.load(values, mixed)
    }
    function refresh() {
        var next = editor.current ? items.map(function(c) { return c.type }).join() + '|' : ''
        if(next !== shape) {
            shape = next
            form.values = {}
            form.fields = !editor.current ? [] : items.length === 0 ? Schema.pageFields
                : Schema.controlFields(items, items.map(function(c) {
                      var props = {}
                      c.propertyKeys().forEach(function(k) { props[k] = true })
                      return props
                  }), Project.readAll('tag').map(function(t) { return t.name }),
                      editor.pageNames())
        }
        load()
    }
    //变量列表变化后重建
    function rebuild() {
        shape = '?'
        refresh()
    }

    Connections {
        target: Project
        function onConfigChanged() { Qt.callLater(root.rebuild) }
    }
    Connections {
        target: editor
        function onRevisionChanged() { Qt.callLater(root.refresh) }
    }
    FormView {
        id: form
        objectName: 'form'
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.topMargin: 4
        onEdited: function(key, value) { editor.setProperty(key, value) }
    }
}
