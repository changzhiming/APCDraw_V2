import QtQuick 2.14
import App.Native 1.0
import "../shared"
import "../shared/Script.js" as GB
import "../shared/Registry.js" as Registry

//一个组态窗口, 编辑器和运行程序共用
Rectangle {
    id: page

    property var editor: null
    property bool runMode: false
    property bool active: false
    property var controls: []

    //保存到工程的窗口属性
    property string pageName: '窗口'
    property string windowType: '嵌入式窗口'
    property int permission: 0
    property real windowWidth: 1000
    property real windowHeight: 800
    property color backgroundColor: '#f8fafc'
    property color borderColor: '#c3cad5'
    property real borderWidth: 1
    property real borderRadius: 0
    property string backgroundImage: ''
    property string enterJS: ''
    property string runJS: ''
    property string leaveJS: ''
    property int timerInterval: 1000
    property int controlInterval: 1000
    readonly property var keys: ['pageName', 'windowType', 'permission', 'windowWidth', 'windowHeight', 'backgroundColor',
        'borderColor', 'borderWidth', 'borderRadius', 'backgroundImage', 'enterJS', 'runJS', 'leaveJS',
        'timerInterval', 'controlInterval']

    width: windowWidth
    height: windowHeight
    color: backgroundColor
    radius: borderRadius
    clip: true
    transformOrigin: Item.TopLeft

    function info() {
        var data = {}
        keys.forEach(function(key) { data[key] = typeof page[key] === 'object' ? page[key].toString() : page[key] })
        return data
    }
    function save() {
        return {pageInfo: info(), childItems: controls.map(function(c) { return c.save() })}
    }
    function load(data) {
        var info = data.pageInfo || {}
        keys.forEach(function(key) { if(info[key] !== undefined) page[key] = info[key] })
        ;(data.childItems || []).forEach(add)
    }
    function add(data) {
        if(!Registry.get(data.type)) {
            console.warn('未知控件类型: ' + data.type)
            return null
        }
        var item = factory.createObject(content, {type: data.type, page: page, runMode: runMode, editor: editor})
        item.restore(data)
        controls = controls.concat([item])
        return item
    }
    function remove(items) {
        var removed = items.slice()
        controls = controls.filter(function(c) { return removed.indexOf(c) < 0 })
        removed.forEach(function(c) { c.visible = false; c.destroy() })
    }
    function runScript(script) {
        if(!script) return
        try {
            eval(script)
        } catch(error) {
            console.warn(pageName + ' 脚本错误: ' + error)
        }
    }

    Component {
        id: factory
        ControlItem {}
    }

    Image {
        anchors.fill: parent
        source: Store.imageUrl(page.backgroundImage)
    }
    EditGrid {
        anchors.fill: parent
        visible: page.editor !== null && page.editor.snap > 0
        zoom: page.parent ? page.parent.scale : 1
    }
    //空白处: 框选和绘制控件
    MouseArea {
        anchors.fill: parent
        enabled: page.editor !== null
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: page.editor.beginDraw(Qt.point(mouse.x, mouse.y), mouse.modifiers)
        onPositionChanged: page.editor.moveDraw(Qt.point(mouse.x, mouse.y))
        onReleased: page.editor.endDraw(Qt.point(mouse.x, mouse.y))
    }
    Item { id: content; anchors.fill: parent }
    Rectangle {
        anchors.fill: parent
        color: 'transparent'
        border.color: page.borderColor
        border.width: page.borderWidth
        radius: page.borderRadius
    }

    //运行期间的定时脚本
    Timer {
        interval: Math.max(50, page.timerInterval)
        repeat: true
        running: page.runMode && page.active && page.runJS !== ''
        onTriggered: GB.runAutomatic(function() { page.runScript(page.runJS) })
    }
    Timer {
        interval: Math.max(50, page.controlInterval)
        repeat: true
        running: page.runMode && page.active
        onTriggered: GB.runAutomatic(function() {
            page.controls.forEach(function(c) { c.runScript(c.runJS) })
        })
    }
    onActiveChanged: {
        if(runMode) GB.runAutomatic(function() { page.runScript(page.active ? page.enterJS : page.leaveJS) })
    }
}
