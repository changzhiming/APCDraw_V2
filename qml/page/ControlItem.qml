import QtQuick 2.14
import App.Native 1.0
import "../shared"
import "../shared/Script.js" as GB
import "../shared/Registry.js" as Registry

//所有控件共用: 属性, 保存/恢复, 脚本, 标签绑定. 外观由 visuals/*.qml 提供
Item {
    id: control

    property string type
    property var page: null
    property bool runMode: false
    readonly property bool live: runMode && page !== null && page.active     //窗口正在显示
    property var editor: null
    property bool selected: false
    property var binding: ({})

    //各类控件的属性, 实际使用哪些见 Registry
    property string text
    property color color
    property real fontSize: 15
    property bool fontBold: false
    property string fontFamily: '宋体'
    property color backgroundColor: 'transparent'
    property color borderColor: 'transparent'
    property real borderWidth: 0
    property real borderRadius: 0
    property color fillColor
    property color offColor
    property real minimum: 0
    property real maximum: 100
    property int sides: 3
    property int range: 300
    property string imageSource
    property string runJS
    property string pressJS
    property string returnJS

    //绑定值; 编辑时给固定值用于预览
    readonly property bool hasTag: runMode && !!binding.tag
    readonly property var value: link.value
    readonly property var shownValue: runMode ? link.value : minimum + (maximum - minimum) * 0.6
    readonly property string display: runMode ? link.display : String(Math.round(shownValue * 10) / 10)
    readonly property bool bad: hasTag && value === undefined
    //未绑定标签时按"运行"状态显示
    readonly property bool isOn: hasTag ? value > 0 : true
    readonly property real ratio: shownValue === undefined || maximum === minimum ? 0
        : Math.max(0, Math.min(1, (shownValue - minimum) / (maximum - minimum)))

    function propertyKeys() { return Object.keys(Registry.get(type).props) }

    function restore(data) {
        var all = Object.assign({}, Registry.get(type).props, data)
        for(var key in all) {
            if(key !== 'type' && control[key] !== undefined) control[key] = all[key]
        }
    }
    function save() {
        var data = {type: type, x: x, y: y, width: width, height: height, z: z, rotation: rotation,
                    opacity: opacity, binding: Object.assign({}, binding)}
        propertyKeys().forEach(function(key) {
            var v = control[key]
            data[key] = typeof v === 'object' ? v.toString() : v
        })
        return data
    }

    function runScript(script) {
        if(!script) return
        try {
            eval(script)
        } catch(error) {
            console.warn(type + ' 脚本错误: ' + error)
        }
    }

    //供脚本使用, 不弹确认框
    function write(v) { GB.write(binding.tag, v) }

    //---- 操作员操作: 需要时先确认, 并显示写入结果 ----
    property string writeState      //空, 写入中, 成功, 失败
    Timer { id: writeTimer; interval: writeState === '失败' ? 4000 : 800; onTriggered: writeState = '' }

    function send(v) {
        writeTimer.stop()
        writeState = '写入中'
        GB.write(binding.tag, v, function(ok, error) {
            writeState = ok ? '成功' : '失败'
            writeTimer.restart()
            if(!ok) GB.message('写入 ' + binding.tag + ' 失败: ' + error)
        })
    }
    function confirmed(question, action) {
        if(String(binding.confirm) === 'true') GB.confirm(question, action)
        else action()
    }
    function operate(v) {
        confirmed('确认将 "' + binding.tag + '" 设为 ' + v + ' ' + GB.unit(binding.tag) + ' ?', function() { send(v) })
    }

    //当前值无效时不能取反
    function toggle() {
        if(value === undefined) GB.message(binding.tag + ' 当前值无效 (' + GB.quality(binding.tag) + '), 不能操作')
        else operate(value ? 0 : 1)
    }

    //按钮点击
    function click() {
        var mode = binding.writeMode || '取反'
        if(hasTag && mode === '取反' && value === undefined) return toggle()
        var v = !hasTag || mode === '点动' ? undefined : mode === '取反' ? (value ? 0 : 1) : mode === '置1' ? 1 : mode === '置0' ? 0 : binding.writeValue
        function run() {
            if(v !== undefined) send(v)
            runScript(pressJS)
        }
        if(mode === '点动') run()
        else confirmed('确认执行 "' + (text || type) + '" ?' + (v !== undefined ? '\n' + binding.tag + ' = ' + v : ''), run)
    }
    //点动: 按下置1, 松开置0
    function hold(down) {
        if(hasTag && binding.writeMode === '点动') send(down ? 1 : 0)
    }
    //输入框回车/失去焦点
    function submit(input, accepted) {
        if(hasTag) {
            if(accepted) operate(input)
        } else {
            text = input
        }
        runScript(returnJS)
    }

    Component.onCompleted: {
        visual.setSource(Registry.visualUrl(type), {control: control})
        if(editor) frame.setSource(editor.frameUrl, {control: control, editor: editor})
    }

    Loader { id: visual; anchors.fill: parent }
    DataBinding { id: link; control: control; colorProperty: Registry.get(control.type).colorTarget }
    Loader { id: frame; anchors.fill: parent; z: 1 }
    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        z: 2
        visible: control.writeState !== ''
        color: 'transparent'
        radius: control.borderRadius + 3
        border.width: 2
        border.color: control.writeState === '失败' ? Theme.fault : control.writeState === '成功' ? Theme.ok : Theme.accent
    }
}
