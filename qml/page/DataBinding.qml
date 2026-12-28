import QtQuick 2.14
import QtQml 2.14
import QtQuick.Controls 2.14
import "../shared/Script.js" as GB

//标签绑定, 动画表达式和事件. 只在窗口显示时生效: 隐藏后不再引用标签, 也就不刷新
Item {
    id: root
    anchors.fill: parent

    property var control
    property string colorProperty: ''

    readonly property var binding: control.binding || ({})
    readonly property bool live: control.live
    readonly property var value: live && binding.tag ? GB.tag(binding.tag) : undefined
    readonly property string display: format(value)

    function format(v) {
        if(v === undefined) return '---'
        var decimals = parseInt(binding.decimals)
        var text = decimals >= 0 ? Number(v).toFixed(decimals) : String(Math.round(v * 1000) / 1000)
        var unit = GB.unit(binding.tag)
        return unit ? text + ' ' + unit : text
    }
    //表达式中可用 value 和 tag('名称')
    function calc(expression) {
        if(!live || !expression) return undefined
        try {
            return GB.expression(expression)(GB, GB.tag, value)
        } catch(error) {
            console.warn('表达式错误: ' + expression + ' ' + error)
            return undefined
        }
    }

    readonly property var visibleResult: calc(binding.visibleExpr)
    readonly property var colorResult: calc(binding.colorExpr)
    readonly property var xResult: calc(binding.xExpr)
    readonly property var yResult: calc(binding.yExpr)
    readonly property var rotationResult: calc(binding.rotationExpr)
    readonly property var scaleResult: calc(binding.scaleExpr)
    readonly property var opacityResult: calc(binding.opacityExpr)

    Binding { target: control; property: 'visible'; value: !!visibleResult; when: visibleResult !== undefined; restoreMode: Binding.RestoreBindingOrValue }
    Binding { target: control; property: root.colorProperty; value: colorResult; when: root.colorProperty !== '' && colorResult !== undefined; restoreMode: Binding.RestoreBindingOrValue }
    Binding { target: control; property: 'x'; value: Number(xResult); when: xResult !== undefined; restoreMode: Binding.RestoreBindingOrValue }
    Binding { target: control; property: 'y'; value: Number(yResult); when: yResult !== undefined; restoreMode: Binding.RestoreBindingOrValue }
    Binding { target: control; property: 'rotation'; value: Number(rotationResult); when: rotationResult !== undefined; restoreMode: Binding.RestoreBindingOrValue }
    Binding { target: control; property: 'scale'; value: Number(scaleResult); when: scaleResult !== undefined; restoreMode: Binding.RestoreBindingOrValue }
    Binding { target: control; property: 'opacity'; value: Number(opacityResult); when: opacityResult !== undefined; restoreMode: Binding.RestoreBindingOrValue }
    Binding { target: control; property: 'enabled'; value: GB.level() >= binding.permission; when: live && binding.permission > 0; restoreMode: Binding.RestoreBindingOrValue }

    property var lastValue      //重新打开窗口时, 值没变就不算变化
    onValueChanged: {
        if(!live || value === lastValue) return
        lastValue = value
        if(binding.changeJS) GB.runAutomatic(function() { control.runScript(binding.changeJS) })
    }

    //悬停显示标签的质量和采集时间
    HoverHandler { id: hover; enabled: root.live && root.control.hasTag && root.control.type !== '趋势图' }
    ToolTip.visible: hover.enabled && hover.hovered
    ToolTip.delay: 600
    ToolTip.text: hover.hovered && hover.enabled ? binding.tag + '\n质量: ' + GB.quality(binding.tag) + '\n时间: ' + timeText(GB.time(binding.tag)) : ''
    function timeText(time) { return time ? Qt.formatDateTime(time, 'yyyy-MM-dd hh:mm:ss') : '从未采集成功' }

    TapHandler {
        enabled: root.live && (!!root.binding.doubleJS || !!root.binding.longPressJS)
        onTapped: if(tapCount === 2) control.runScript(root.binding.doubleJS)
        onLongPressed: control.runScript(root.binding.longPressJS)
    }
}
