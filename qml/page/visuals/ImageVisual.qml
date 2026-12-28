import QtQuick 2.14
import App.Native 1.0
import "../../shared"
import "../../shared/Rules.js" as Rules
import "../../components"

//图片: 绑定变量后按数值切换; 数据无效时不显示状态图片, 避免误认为当前状态
Item {
    id: root
    property var control

    readonly property string shown: {
        if(control.hasTag) {
            if(control.value === undefined) return control.badImage || control.imageSource
            var state = Rules.match(control.stateImages, control.value, 'image')
            return state ? state.image : control.imageSource
        }
        //编辑时没有默认图片就预览第一个状态
        if(control.runMode || control.imageSource) return control.imageSource
        return control.stateImages.length ? control.stateImages[0].image : ''
    }

    //还没有选择图片时显示占位框
    Rectangle {
        anchors.fill: parent
        visible: root.shown === ''
        color: Theme.field
        border.color: Theme.border
        Icon { anchors.centerIn: parent; symbol: 'image'; size: Math.max(12, Math.min(48, Math.min(parent.width, parent.height) / 2)); color: Theme.off }
    }
    Image {
        anchors.fill: parent
        visible: root.shown !== ''
        source: root.shown === '' ? '' : Store.imageUrl(root.shown)
        sourceSize.width: width
        sourceSize.height: height
    }
    Icon {
        anchors.right: parent.right
        anchors.top: parent.top
        visible: root.control.bad
        symbol: 'warning'
        color: Theme.warn
        size: Math.max(12, Math.min(24, root.width / 3))
    }
}
