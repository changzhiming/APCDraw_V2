import QtQuick 2.14
import QtQuick.Controls 2.14
import "../shared"

//按字段定义生成表单, 字段说明见 Schema.js
Flickable {
    id: root
    property var fields: []
    property var values: ({})
    property var mixed: ({})            //多选时值不一致的字段
    property var locked: []             //禁止修改的字段
    property bool live: false           //true: 每次按键就提交
    property int labelWidth: 56
    property var collapsed: ({})        //已折叠的分组
    property int revision: 0
    property var prepared: []
    property var picker: null           //图库, 有图片字段时需要
    signal edited(string key, var value)

    //选图由表单处理: 选图期间表单行可能被重建
    function apply(key, value) {
        commit(key, value)
        load(values, mixed)
    }
    function pickImage(key) {
        picker.pick(values[key], function(source) { apply(key, source) })
    }
    function pickState(key, index) {
        var list = JSON.parse(values[key] || '[]')
        picker.pick(list[index].image, function(source) {
            list[index].image = source
            apply(key, JSON.stringify(list))
        })
    }

    function load(object, mixedKeys) {
        values = object
        mixed = mixedKeys || {}
        revision++
        for(var i = 0; i < repeater.count; i++) repeater.itemAt(i).load()
    }
    function commit(key, value) {
        values[key] = value
        if(mixed[key]) mixed[key] = false
        revision++
        edited(key, value)
    }
    function isShown(field, revision, collapsed) {
        if(field.type === 'section') return true
        if(field.section && collapsed[field.section]) return false
        for(var key in field.when || {}) {
            var value = values[key]
            var allowed = field.when[key]
            if(allowed === '*' ? !value : allowed.indexOf(value) < 0) return false
        }
        return true
    }
    function countSet(section, revision) {
        return prepared.filter(function(f) { return f.section === section && f.key && values[f.key] }).length
    }
    function toggleSection(title) {
        var next = Object.assign({}, collapsed)
        next[title] = !next[title]
        collapsed = next
    }

    onFieldsChanged: {
        var section = '', closed = Object.assign({}, collapsed)
        prepared = fields.map(function(field) {
            if(field.type === 'section') {
                section = field.label
                if(closed[section] === undefined) closed[section] = !!field.closed
                return field
            }
            return Object.assign({section: section}, field)
        })
        collapsed = closed
    }

    clip: true
    contentWidth: width - 12
    contentHeight: flow.height + 8
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { policy: root.contentHeight > root.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }

    Flow {
        id: flow
        width: root.contentWidth
        spacing: 6
        Repeater {
            id: repeater
            model: root.prepared
            FormField { form: root; field: modelData }
        }
    }
}
