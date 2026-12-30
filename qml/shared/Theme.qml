pragma Singleton
import QtQuick 2.14

//现代工业组态风 (浅钢灰工作台): 统一冷灰层级, 工业蓝强调, 红黄绿只用于状态
QtObject {
    readonly property color background: '#e3e7ec'
    readonly property color panel: '#f3f5f8'
    readonly property color header: '#e5e9f0'
    readonly property color chrome: '#dce1e8'
    readonly property color hover: '#dde7f1'
    readonly property color selected: '#cde0f2'
    readonly property color field: '#ffffff'
    readonly property color border: '#c4ccd6'
    readonly property color borderStrong: '#a6b2c0'
    readonly property color text: '#1c2430'
    readonly property color icon: '#334155'
    readonly property color dim: '#5e6b7c'
    readonly property color accent: '#006699'
    readonly property color ok: '#16a34a'
    readonly property color warn: '#d97706'
    readonly property color fault: '#dc2626'
    readonly property color off: '#98a3b2'
    readonly property color canvas: '#cfd6df'

    //运行态顶部状态栏 (深岩灰, 突出设备灯和报警)
    readonly property color runBar: '#22303c'
    readonly property color runBarHover: '#314454'
    readonly property color runBarText: '#edf2f7'
    readonly property color runBarDim: '#9eb0c2'
    readonly property color runBarAccent: '#38a3d1'

    readonly property string mono: 'Monospace'
    readonly property int radius: 2
    readonly property int fontSize: 13
    readonly property int smallSize: 12
    readonly property int fieldHeight: 28

    function levelColor(level) {
        return level === '紧急' ? fault : level === '严重' ? '#ea580c' : level === '一般' ? warn : accent
    }
}
