import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.Native 1.0
import "../shared"
import "../shared/Script.js" as GB
import "../shared/Rules.js" as Rules
import "../shared/Schema.js" as Schema

//表单的一行. 内容改变时调用 form.commit, 未改变时不提交, 避免多选时互相覆盖
Item {
    id: line
    property var form
    property var field
    property string loaded
    property string error
    readonly property string kind: field.type || 'text'
    readonly property bool mixed: form.revision >= 0 && form.mixed[field.key] === true
    readonly property bool above: kind === 'script' || kind === 'states' || kind === 'list' || kind === 'formula'     //标题在上方, 编辑框占满整行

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
                       : line.kind === 'script' ? script : line.kind === 'color' ? colorEditor : line.kind === 'image' ? imageEditor : line.kind === 'states' ? states : line.kind === 'list' ? list : line.kind === 'formula' ? formula : input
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
                color: hover.hovered ? Theme.hover : Theme.header
                border.color: Theme.border
                Rectangle { width: 2; height: parent.height; color: Theme.accent }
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
                           : line.kind === 'number' && value && isNaN(Number(value)) ? '请输入数字'
                           : line.kind === 'condition' && value && !Rules.parse(value) ? '写法: 1  !=0  >=80  10~20' : ''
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
                line.error = unknown.length ? '变量不存在: ' + unknown.join(' ') : ''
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
            ColorPopup {
                id: swatches
                y: Theme.fieldHeight + 2
                onPicked: { field.text = value; line.push(value) }
            }
        }
    }
    Component {
        id: imageEditor
        Item {
            height: 48
            function show(value) {}
            Rectangle {
                width: 48; height: 48
                radius: Theme.radius
                color: Theme.header
                border.color: Theme.border
                Image {
                    anchors.fill: parent
                    anchors.margins: 3
                    fillMode: Image.PreserveAspectFit
                    source: line.loaded ? Store.imageUrl(line.loaded) : ''
                }
                Icon { anchors.centerIn: parent; visible: line.loaded === ''; symbol: 'image'; color: Theme.off }
            }
            AppButton { x: 56; y: 10; iconName: 'open'; text: line.mixed ? '多个值' : '图库'; onClicked: form.pickImage(line.field.key) }
            AppButton { anchors.right: parent.right; y: 10; width: 28; iconName: 'close'; enabled: line.loaded !== '' || line.mixed; onClicked: { line.loaded = ' '; line.push('') } }
        }
    }
    Component {
        id: states
        //每行: 条件, 以及 field.columns 指定的文字/颜色/图片
        Column {
            id: list
            spacing: 4
            height: implicitHeight
            property var rows: []
            property string current
            readonly property var columns: line.field.columns
            function has(name) { return columns.indexOf(name) >= 0 }
            //内容没变时不重建各行, 否则正在点击的按钮会被销毁
            function show(value) {
                if(value === current) return
                current = value
                rows = JSON.parse(value || '[]')
            }
            function submit(next) {
                var text = JSON.stringify(next)
                show(text)
                line.push(text)
            }
            function change(index, key, value) {
                if(rows[index][key] === value) return
                var next = JSON.parse(current)
                next[index][key] = value
                submit(next)
            }
            function remove(index) {
                var next = JSON.parse(current)
                next.splice(index, 1)
                submit(next)
            }
            Repeater {
                model: list.rows
                RowLayout {
                    width: list.width
                    height: 36
                    spacing: 4
                    Label { text: '值'; color: Theme.dim; font.pixelSize: Theme.smallSize }
                    AppField {
                        Layout.fillWidth: !list.has('text')
                        Layout.preferredWidth: 62
                        text: modelData.when
                        font.family: Theme.mono
                        invalid: Rules.parse(text) === null
                        placeholderText: '1  >=80'
                        onEditingFinished: list.change(index, 'when', text)
                    }
                    AppField {
                        visible: list.has('text')
                        Layout.fillWidth: true
                        Layout.preferredWidth: 60
                        text: modelData.text || ''
                        placeholderText: '文字'
                        onEditingFinished: list.change(index, 'text', text)
                    }
                    Rectangle {
                        visible: list.has('color')
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                        radius: Theme.radius
                        color: modelData.color || 'transparent'
                        border.color: Theme.off
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: rowColors.open() }
                        ColorPopup { id: rowColors; y: 30; onPicked: list.change(index, 'color', value) }
                    }
                    Rectangle {
                        visible: list.has('image')
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        radius: Theme.radius
                        color: Theme.header
                        border.color: modelData.image ? Theme.border : Theme.fault
                        Image {
                            anchors.fill: parent
                            anchors.margins: 2
                            fillMode: Image.PreserveAspectFit
                            source: modelData.image ? Store.imageUrl(modelData.image) : ''
                        }
                        Icon { anchors.centerIn: parent; visible: !modelData.image; symbol: 'image'; color: Theme.off }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: form.pickState(line.field.key, index) }
                    }
                    AppButton {
                        Layout.preferredWidth: 28
                        iconName: 'delete'
                        onClicked: list.remove(index)
                    }
                }
            }
            AppButton {
                iconName: 'add'
                text: line.mixed ? '多个值, 重新设置' : '添加'
                onClicked: {
                    var next = JSON.parse(list.current || '[]')
                    var row = {when: String(next.length)}
                    if(list.has('text')) row.text = ''
                    if(list.has('color')) row.color = '#dc2626'
                    if(list.has('image')) row.image = ''
                    list.submit(next.concat([row]))
                }
            }
        }
    }
    Component {
        id: formula
        //自由输入公式, 变量可从列表点选插入
        RowLayout {
            spacing: 4
            height: Theme.fieldHeight
            function show(value) {
                expression.text = value
                line.error = Schema.formulaError(value)
            }
            AppField {
                id: expression
                Layout.fillWidth: true
                font.family: Theme.mono
                placeholderText: line.mixed ? '多个值' : line.field.hint || ''
                invalid: line.error !== ''
                onTextEdited: line.error = Schema.formulaError(text)
                onEditingFinished: line.push(text)
            }
            AppButton {
                id: insert
                iconName: 'add'
                text: '变量'
                onClicked: {
                    variables.model = (line.field.self ? [{tag: '值', title: '{值}  ' + line.field.self}] : []).concat(line.field.names()
                        .filter(function(name) { return name !== line.form.values.name })
                        .map(function(name) { return {tag: name, title: name} }))
                    inserter.open()
                }
                Popup {
                    id: inserter
                    x: parent.width - width
                    y: parent.height + 2
                    width: 220
                    padding: 4
                    background: Rectangle { radius: Theme.radius; color: Theme.panel; border.color: Theme.off }
                    contentItem: ListView {
                        id: variables
                        implicitHeight: Math.min(contentHeight, 240)
                        clip: true
                        ScrollBar.vertical: ScrollBar {}
                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 28
                            color: optionHover.hovered ? Theme.hover : 'transparent'
                            Label { x: 6; width: parent.width - 10; height: parent.height; verticalAlignment: Text.AlignVCenter; text: modelData.title; elide: Text.ElideRight }
                            HoverHandler { id: optionHover }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    expression.insert(expression.cursorPosition, '{' + modelData.tag + '}')
                                    line.error = Schema.formulaError(expression.text)
                                    line.push(expression.text)
                                    inserter.close()
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    Component {
        id: list
        ListField { owner: line }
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
