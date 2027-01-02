import QtQuick
import QtQuick.Controls
import "../shared"
import "../shared/Schema.js" as Schema

//可增减行的列表, 值为 JSON 文本. 每列由 owner.field.columns 定义:
//key, label, width (缺省时分配剩余宽度), options (下拉选项), editable, strict (只允许选项内的值), def, hint
Column {
    id: list
    property var owner       //所在的 FormField
    property string current
    property var rows: []
    readonly property var columns: owner.field.columns
    readonly property real fillWidth: {
        var fixed = 28 + 4 * columns.length, fills = 0
        columns.forEach(function(c) { if(c.width) fixed += c.width; else fills++ })
        return Math.floor((width - fixed) / Math.max(1, fills))
    }
    spacing: 4
    height: implicitHeight

    function show(value) {
        if(value === current) return
        current = value
        rows = Schema.parseList(value) || []
    }
    //各行保留自己的输入框, 改一个值不重建, 否则焦点会丢失
    function change(index, key, value) {
        var next = Schema.parseList(current) || []
        if(!next[index] || next[index][key] === value) return
        next[index][key] = value
        current = JSON.stringify(next)
        owner.push(current)
    }
    function submit(next) {
        var text = JSON.stringify(next)
        show(text)
        owner.push(text)
    }
    function add() {
        list.forceActiveFocus()     //先提交正在输入的内容
        var row = {}
        columns.forEach(function(c) { row[c.key] = c.def || '' })
        submit((Schema.parseList(current) || []).concat([row]))
    }
    function remove(index) {
        list.forceActiveFocus()
        var next = Schema.parseList(current) || []
        next.splice(index, 1)
        submit(next)
    }

    Row {
        visible: list.rows.length > 0
        spacing: 4
        Repeater {
            model: list.columns
            Label { width: modelData.width || list.fillWidth; text: modelData.label; color: Theme.dim; font.pixelSize: 11; elide: Text.ElideRight }
        }
    }
    Repeater {
        model: list.rows
        Row {
            id: entry
            readonly property int rowIndex: index
            readonly property var row: modelData
            spacing: 4
            Repeater {
                model: list.columns
                AppComboBox {
                    id: box
                    readonly property string key: modelData.key
                    readonly property bool strict: !!modelData.strict
                    function submit(text) {
                        invalid = strict && text !== '' && modelData.options.indexOf(text) < 0
                        list.change(entry.rowIndex, key, text)
                    }
                    width: modelData.width || list.fillWidth
                    model: modelData.options
                    editable: !!modelData.editable
                    placeholder: modelData.hint || ''
                    onActivated: submit(textAt(index))
                    onAccepted: submit(editText)
                    onActiveFocusChanged: if(!activeFocus && editable) submit(editText)
                    Component.onCompleted: {
                        var value = entry.row[key] === undefined ? '' : String(entry.row[key])
                        currentIndex = find(value)
                        if(editable) editText = value
                        invalid = strict && value !== '' && modelData.options.indexOf(value) < 0
                    }
                }
            }
            AppButton { width: 28; iconName: 'delete'; onClicked: list.remove(entry.rowIndex) }
        }
    }
    AppButton {
        iconName: 'add'
        text: owner.mixed ? '多个值, 重新设置' : owner.field.add
        onClicked: list.add()
    }
}
