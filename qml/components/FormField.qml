import QtQuick 2.14
import Qt.labs.platform 1.1
import QtQuick.Controls 2.14
import "../shared"
import "../shared/Script.js" as GB

//表单的一行. 内容改变时调用 form.commit, 未改变时不提交, 避免多选时互相覆盖
Item {
    id: line
    property var form
    property var field
    property string loaded
    property string error
    readonly property string kind: field.type || 'text'
    readonly property bool mixed: form.revision >= 0 && form.mixed[field.key] === true
    readonly property bool above: kind === 'script'     //标题在上方, 编辑框占满整行

    visible: form.isShown(field, form.revision, form.collapsed)
    enabled: form.locked.indexOf(field.key) < 0
    width: field.half ? Math.floor((form.contentWidth - 8) / 2) : form.contentWidth
    height: kind === 'section' ? 32 : editor.y + editor.height + (error ? 18 : 0)

    function push(text) {
        if(text === loaded) return
        loaded = text
        form.commit(field.key, text)
    }
    function load() {
        if(kind === 'section' || !editor.item) return
        var value = mixed ? undefined : form.values[field.key]
        loaded = value === undefined || value === null ? '' : String(value)
        error = ''
        editor.item.show(loaded)
    }

    Label {
        id: caption
        visible: line.kind !== 'section'
        width: line.above ? parent.width : form.labelWidth
        height: line.above ? 20 : Theme.fieldHeight
        verticalAlignment: Text.AlignVCenter
        text: line.field.label || ''
        color: Theme.dim
        font.pixelSize: Theme.smallSize
        elide: Text.ElideRight
    }
    Loader {
        id: editor
        x: line.above || line.kind === 'section' ? 0 : form.labelWidth + 6
        y: line.above ? caption.height : 0
        width: parent.width - x
        sourceComponent: line.kind === 'section' ? section : line.kind === 'combo' ? combo : line.kind === 'bool' ? toggle
                       : line.kind === 'script' ? script : line.kind === 'color' ? colorEditor : line.kind === 'file' ? fileEditor : input
        onLoaded: line.load()
    }
    Label {
        anchors.bottom: parent.bottom
        x: editor.x
        width: editor.width
        visible: line.error !== ''
        text: line.error
        color: Theme.fault
        font.pixelSize: 11
        elide: Text.ElideRight
    }

    Component {
        id: section
        Item {
            readonly property bool closed: form.collapsed[line.field.label] === true
            readonly property int used: line.field.count ? form.countSet(line.field.label, form.revision) : 0
            height: 32
            Rectangle {
                anchors.fill: parent
                anchors.topMargin: 4
                anchors.bottomMargin: 2
                radius: Theme.radius
                color: hover.hovered ? Theme.selected : Theme.header
            }
            HoverHandler { id: hover }
            MouseArea { anchors.fill: parent; onClicked: form.toggleSection(line.field.label) }
            Icon { id: arrow; x: 6; y: 10; size: 14; symbol: parent.closed ? 'chevron-right' : 'chevron-down'; color: Theme.dim }
            Label { anchors.left: arrow.right; anchors.leftMargin: 4; y: 4; height: 26; verticalAlignment: Text.AlignVCenter; text: line.field.label; font.bold: true; font.pixelSize: Theme.smallSize }
            Rectangle {
                visible: parent.used > 0
                anchors.right: parent.right
                anchors.rightMargin: 8
                y: 9
                width: 18; height: 16; radius: 8
                color: Theme.accent
                Label { anchors.centerIn: parent; text: parent.parent.used; color: '#ffffff'; font.pixelSize: 11 }
            }
        }
    }
    Component {
        id: input
        AppField {
            function show(value) { text = value }
            echoMode: line.kind === 'password' ? TextInput.Password : TextInput.Normal
            placeholderText: line.mixed ? '多个值' : line.field.hint || ''
            suffix: line.field.unit || ''
            font.family: line.field.code ? Theme.mono : Qt.application.font.family
            onTextEdited: {
                check(text)
                if(form.live) line.push(text)
            }
            onEditingFinished: line.push(text)
            function check(value) {
                line.error = line.field.code && value ? GB.syntaxError('return (' + value + ')')
                           : line.kind === 'number' && value && isNaN(Number(value)) ? '请输入数字' : ''
            }
            invalid: line.error !== ''
        }
    }
    Component {
        id: combo
        AppComboBox {
            id: box
            //空值显示为 field.empty
            function title(value) { return value === '' && line.field.empty ? line.field.empty : value }
            function value(title) { return line.field.empty && title === line.field.empty ? '' : title }
            function show(value) {
                currentIndex = line.mixed ? -1 : find(title(value))
                if(editable) editText = title(value)
                check(value)
            }
            function check(value) {
                if(!line.field.strict || !value) return line.error = ''
                var unknown = value.split(/[;；,，]/).filter(function(name) { return name.trim() !== '' && line.field.options.indexOf(name.trim()) < 0 })
                line.error = unknown.length ? '标签不存在: ' + unknown.join(' ') : ''
            }
            function submit(title) {
                check(value(title))
                line.push(value(title))
            }
            model: line.field.fonts ? Qt.fontFamilies() : line.field.options.map(title)
            editable: !!line.field.editable
            placeholder: line.mixed ? '多个值' : line.field.hint || ''
            invalid: line.error !== ''
            onActivated: submit(textAt(index))
            onAccepted: submit(editText)
            onActiveFocusChanged: if(!activeFocus && editable) submit(editText)
        }
    }
    Component {
        id: toggle
        AppSwitch {
            function show(value) { checked = value === 'true' }
            onToggled: line.push(String(checked))
        }
    }
    Component {
        id: colorEditor
        Item {
            height: Theme.fieldHeight
            function show(value) { field.text = value }
            function submit(value) {
                if(/^#([0-9a-fA-F]{6}|[0-9a-fA-F]{8})$|^[a-zA-Z]+$/.test(value)) line.push(value)
                else field.text = line.loaded
            }
            AppField {
                id: field
                anchors.fill: parent
                leftPadding: 32
                font.family: Theme.mono
                font.pixelSize: Theme.smallSize
                placeholderText: line.mixed ? '多个值' : ''
                onEditingFinished: submit(text)
            }
            Rectangle {
                x: 5; y: 5
                width: 20; height: 18
                radius: 3
                color: line.loaded || 'transparent'
                border.color: Theme.off
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: swatches.open() }
            }
            Popup {
                id: swatches
                y: Theme.fieldHeight + 2
                padding: 8
                background: Rectangle { radius: Theme.radius; color: Theme.panel; border.color: Theme.off }
                Grid {
                    columns: 6
                    spacing: 4
                    Repeater {
                        model: ['#000000', '#1f2937', '#475569', '#94a3b8', '#cbd5e1', '#ffffff', '#f1f5f9', '#fef3c7', '#22c55e', '#16a34a', '#d97706', '#ea580c',
                            '#dc2626', '#b91c1c', '#1769c4', '#3b9ae8', '#7c3aed', '#0891b2']
                        Rectangle {
                            width: 24; height: 24; radius: 3
                            color: modelData
                            border.color: Theme.border
                            MouseArea { anchors.fill: parent; onClicked: { field.text = modelData; line.push(modelData); swatches.close() } }
                        }
                    }
                }
            }
        }
    }
    Component {
        id: fileEditor
        Item {
            height: Theme.fieldHeight
            function show(value) {}
            AppField { anchors.fill: parent; anchors.rightMargin: 64; readOnly: true; text: line.loaded ? '已设置' : ''; placeholderText: line.mixed ? '多个值' : '未设置' }
            AppButton { anchors.right: clear.left; anchors.rightMargin: 4; width: 28; iconName: 'open'; onClicked: dialog.open() }
            AppButton { id: clear; anchors.right: parent.right; width: 28; iconName: 'close'; enabled: line.loaded !== '' || line.mixed; onClicked: { line.loaded = ' '; line.push('') } }
            FileDialog {
                id: dialog
                nameFilters: ['图片 (*.png *.jpg *.gif *.svg)', 'All files (*)']
                onAccepted: line.push(dialog.file.toString())
            }
        }
    }
    Component {
        id: script
        TextArea {
            id: area
            function show(value) { text = value }
            selectByMouse: true
            wrapMode: TextEdit.Wrap
            font.family: Theme.mono
            font.pixelSize: Theme.smallSize
            placeholderText: line.mixed ? '多个值' : line.field.hint || ''
            leftPadding: 8
            height: Math.max(56, implicitHeight)
            background: Rectangle {
                radius: Theme.radius
                color: Theme.field
                border.color: line.error ? Theme.fault : area.activeFocus ? Theme.accent : Theme.border
            }
            onTextChanged: {
                if(!activeFocus) return
                line.error = GB.syntaxError(text)
                if(form.live) line.push(text)
            }
            onActiveFocusChanged: if(!activeFocus) line.push(text)
        }
    }
}
