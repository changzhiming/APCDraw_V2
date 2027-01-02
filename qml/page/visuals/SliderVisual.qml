import QtQuick
import QtQuick.Controls
import "../../shared"

//拖动后松开才写入; 数据无效时不能拖动
Slider {
    id: slider
    property var control
    readonly property var shown: control.runMode ? control.value : control.shownValue
    property real start

    from: control.minimum
    to: control.maximum
    stepSize: {
        var decimals = parseInt(control.binding.decimals)
        return decimals > 0 ? Math.pow(10, -decimals) : Math.abs(to - from) >= 10 ? 1 : Math.abs(to - from) / 100
    }
    snapMode: Slider.SnapAlways
    orientation: height > width ? Qt.Vertical : Qt.Horizontal
    focusPolicy: Qt.NoFocus
    enabled: !control.runMode || (control.hasTag && control.value !== undefined)

    function refresh() { if(!pressed) value = shown === undefined ? from : shown }
    onShownChanged: refresh()
    onFromChanged: refresh()
    onToChanged: refresh()
    Component.onCompleted: refresh()
    Connections {
        target: slider.control
        function onWriteStateChanged() { if(slider.control.writeState === '失败') slider.refresh() }
    }
    onPressedChanged: {
        if(pressed) {
            start = value
            return
        }
        if(value === start) return refresh()
        var target = Math.round(value * 1e6) / 1e6
        //需要确认时先回到当前值, 取消后不会停在未写入的位置
        if(String(control.binding.confirm) === 'true') refresh()
        control.operate(target)
    }

    ToolTip {
        parent: slider.handle
        visible: slider.pressed
        text: String(Math.round(slider.value * 1000) / 1000)
    }
}
