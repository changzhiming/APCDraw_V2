.pragma library

//控件注册表. 新增控件: 写一个 visuals/*.qml, 在这里登记

var textStyle = {fontSize: 15, fontBold: false, fontFamily: '宋体'}
var boxStyle = {backgroundColor: 'transparent', borderColor: '#b8c1cc', borderWidth: 0, borderRadius: 4}
var widgetProps = {text: '', color: '#374151', fillColor: '#22c55e', offColor: '#a8b1bd', minimum: 0, maximum: 100, runJS: ''}

function merge() {
    var result = {}
    for(var i = 0; i < arguments.length; i++) Object.assign(result, arguments[i])
    return result
}
function widget(visual, width, height, extra) {
    return {visual: visual, size: [width, height], colorTarget: 'fillColor', props: merge(widgetProps, extra || {})}
}

var types = {
    '文本': {visual: 'LabelVisual', size: [120, 36], colorTarget: 'backgroundColor',
             props: merge(textStyle, boxStyle, {text: '文本', color: '#1f2937', runJS: ''})},
    '按钮': {visual: 'ButtonVisual', size: [110, 44], colorTarget: 'backgroundColor',
             props: merge(textStyle, boxStyle, {text: '按钮', color: '#ffffff', backgroundColor: '#1769c4', borderWidth: 1, borderColor: '#135aa8', runJS: '', pressJS: ''})},
    '输入': {visual: 'InputVisual', size: [140, 40], colorTarget: 'backgroundColor',
             props: merge(textStyle, boxStyle, {text: '', color: '#1f2937', backgroundColor: '#ffffff', borderWidth: 1, runJS: '', returnJS: ''})},
    '图片': {visual: 'ImageVisual', size: [100, 100], colorTarget: '',
             props: {imageSource: '', runJS: ''}},
    '矩形': widget('ShapeVisual', 140, 90, {fillColor: '#cbd5e1'}),
    '圆形': widget('ShapeVisual', 90, 90, {fillColor: '#cbd5e1'}),
    '多边形': widget('ShapeVisual', 90, 90, {fillColor: '#cbd5e1', sides: 3}),
    '线条': widget('ShapeVisual', 160, 24, {fillColor: '#94a3b8'}),
    '指示灯': widget('LampVisual', 60, 60),
    '仪表盘': widget('GaugeVisual', 160, 160),
    '液位计': widget('LevelVisual', 80, 180, {fillColor: '#3b9ae8'}),
    '温度计': widget('LevelVisual', 60, 180, {fillColor: '#e5484d'}),
    '数码管': widget('DigitsVisual', 160, 64, {fillColor: '#15803d'}),
    '开关': widget('SwitchVisual', 100, 56),
    '电机': widget('RotorVisual', 100, 100),
    '水泵': widget('RotorVisual', 100, 100),
    '阀门': widget('ValveVisual', 100, 90),
    '趋势图': {visual: 'TrendVisual', size: [640, 260], colorTarget: '', props: {range: 300}}
}

var groups = [
    {title: '基本', types: ['文本', '按钮', '输入', '图片']},
    {title: '图元', types: ['矩形', '圆形', '多边形', '线条']},
    {title: '工业组件', types: ['指示灯', '开关', '电机', '水泵', '阀门', '仪表盘', '液位计', '温度计', '数码管', '趋势图']}
]

var icons = {'文本': 't-text', '按钮': 't-button', '输入': 't-input', '图片': 't-image', '矩形': 't-rect', '圆形': 't-circle',
    '多边形': 't-polygon', '线条': 't-line', '指示灯': 't-lamp', '开关': 't-switch', '电机': 't-motor', '水泵': 't-pump',
    '阀门': 't-valve', '仪表盘': 't-gauge', '液位计': 't-level', '温度计': 't-thermo', '数码管': 't-digits', '趋势图': 't-trend'}

function get(type) { return types[type] }
function visualUrl(type) { return 'qrc:/page/visuals/' + types[type].visual + '.qml' }
