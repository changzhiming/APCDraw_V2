pragma Singleton
import QtQuick 2.14

//浅色工业风: 白色面板, 浅灰底, 蓝色强调, 红黄绿只用于状态
QtObject {
    readonly property color background: '#e9edf2'
    readonly property color panel: '#ffffff'
    readonly property color header: '#f5f7fa'
    readonly property color hover: '#edf3fb'
    readonly property color selected: '#dceafc'
    readonly property color field: '#ffffff'
    readonly property color border: '#d3d9e2'
    readonly property color text: '#1f2937'
    readonly property color icon: '#374151'
    readonly property color dim: '#6b7280'
    readonly property color accent: '#1769c4'
    readonly property color ok: '#16a34a'
    readonly property color warn: '#d97706'
    readonly property color fault: '#dc2626'
    readonly property color off: '#a8b1bd'
    readonly property color canvas: '#dde2e9'

    readonly property string mono: 'Monospace'
    readonly property int radius: 4
    readonly property int fontSize: 13
    readonly property int smallSize: 12
    readonly property int fieldHeight: 28

    function levelColor(level) {
        return level === '紧急' ? fault : level === '严重' ? '#ea580c' : level === '一般' ? warn : accent
    }
}
