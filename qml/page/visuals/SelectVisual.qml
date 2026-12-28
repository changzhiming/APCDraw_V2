import QtQuick 2.14
import "../../shared/Script.js" as GB
import "../../shared/Rules.js" as Rules
import "../../components"

//下拉选择: 显示当前值对应的选项, 选择后写入该项的值
AppComboBox {
    id: box
    property var control
    readonly property int matched: {
        if(!control.runMode) return control.options.length ? 0 : -1
        if(control.value === undefined) return -1
        for(var i = 0; i < control.options.length; i++) {
            if(Rules.test(control.options[i].when, control.value)) return i
        }
        return -1
    }

    function refresh() { currentIndex = matched }
    onMatchedChanged: refresh()
    onModelChanged: refresh()
    Component.onCompleted: refresh()

    model: control.options.map(function(o) { return o.text || o.when })
    placeholder: control.bad ? '无效' : '请选择'
    font.pixelSize: control.fontSize
    font.family: control.fontFamily
    enabled: !control.runMode || control.hasTag
    onActivated: {
        var target = Number(control.options[index].when)
        refresh()       //显示以实际值为准
        if(isNaN(target)) GB.message('选项的值必须是数字')
        else control.operate(target)
    }
}
