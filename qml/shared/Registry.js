.pragma library

//控件注册表. 新增控件: 写一个 visuals/*.qml, 在这里登记

var textStyle = {fontSize: 15, fontBold: false, fontFamily: '宋体'}
var boxStyle = {backgroundColor: 'transparent', borderColor: '#b8c1cc', borderWidth: 0, borderRadius: 4}
var widgetProps = {text: '', color: '#374151', fillColor: '#22c55e', offColor: '#a8b1bd', minimum: 0, maximum: 100, rules: [], runJS: ''}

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
             props: merge(textStyle, boxStyle, {text: '文本', color: '#1f2937', rules: [], runJS: ''})},
    '按钮': {visual: 'ButtonVisual', size: [110, 44], colorTarget: 'backgroundColor',
             props: merge(textStyle, boxStyle, {text: '按钮', color: '#ffffff', backgroundColor: '#1769c4', borderWidth: 1, borderColor: '#135aa8', rules: [], runJS: '', pressJS: ''})},
    '输入': {visual: 'InputVisual', size: [140, 40], colorTarget: 'backgroundColor',
             props: merge(textStyle, boxStyle, {text: '', color: '#1f2937', backgroundColor: '#ffffff', borderWidth: 1, rules: [], runJS: '', returnJS: ''})},
    '滑块': {visual: 'SliderVisual', size: [220, 40], colorTarget: '', props: {minimum: 0, maximum: 100, runJS: ''}},
    '下拉选择': {visual: 'SelectVisual', size: [140, 36], colorTarget: '',
             props: {fontSize: 14, fontFamily: '宋体', options: [{when: '0', text: '手动'}, {when: '1', text: '自动'}], runJS: ''}},
    '时钟': {visual: 'ClockVisual', size: [220, 36], colorTarget: 'backgroundColor',
             props: merge(textStyle, boxStyle, {color: '#1f2937', timeFormat: 'yyyy-MM-dd hh:mm:ss', runJS: ''})},
    '状态文本': {visual: 'StateTextVisual', size: [110, 36], colorTarget: 'backgroundColor',
             props: merge(textStyle, boxStyle, {text: '状态', color: '#ffffff', backgroundColor: '#64748b', runJS: '',
                 rules: [{when: '0', text: '停止', color: '#64748b'}, {when: '1', text: '运行', color: '#16a34a'}, {when: '2', text: '故障', color: '#dc2626'}]})},
    '数值卡': {visual: 'CardVisual', size: [180, 90], colorTarget: 'fillColor',
             props: merge(textStyle, boxStyle, {text: '名称', color: '#475569', backgroundColor: '#ffffff', borderWidth: 1, fillColor: '#1769c4', rules: [], runJS: ''})},
    '进度条': widget('ProgressVisual', 220, 28, {fillColor: '#3b9ae8'}),
    '报警列表': {visual: 'AlarmListVisual', size: [640, 200], colorTarget: '', props: {fontSize: 13, runJS: ''}},
    '流动管道': widget('FlowVisual', 200, 24, {fillColor: '#3b9ae8'}),
    '传送带': widget('FlowVisual', 240, 70),
    '风机': widget('RotorVisual', 100, 100),
    '储罐': widget('LevelVisual', 120, 180, {fillColor: '#3b9ae8'}),
    '图片': {visual: 'ImageVisual', size: [100, 100], colorTarget: '',
             props: {imageSource: '', badImage: '', stateImages: [], runJS: ''}},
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
    {title: '基本', types: ['文本', '按钮', '输入', '滑块', '下拉选择', '图片', '时钟']},
    {title: '图元', types: ['矩形', '圆形', '多边形', '线条']},
    {title: '状态与数据', types: ['指示灯', '开关', '状态文本', '数值卡', '仪表盘', '进度条', '数码管', '趋势图', '报警列表']},
    {title: '工业设备', types: ['电机', '水泵', '风机', '阀门', '流动管道', '传送带', '储罐', '液位计', '温度计']}
]

var icons = {'文本': 't-text', '按钮': 't-button', '输入': 't-input', '图片': 't-image', '矩形': 't-rect', '圆形': 't-circle',
    '多边形': 't-polygon', '线条': 't-line', '指示灯': 't-lamp', '开关': 't-switch', '电机': 't-motor', '水泵': 't-pump',
    '阀门': 't-valve', '仪表盘': 't-gauge', '液位计': 't-level', '温度计': 't-thermo', '数码管': 't-digits', '趋势图': 't-trend',
    '滑块': 't-slider', '下拉选择': 't-select', '时钟': 't-clock', '状态文本': 't-state', '数值卡': 't-card', '进度条': 't-progress',
    '报警列表': 't-alarms', '流动管道': 't-flow', '传送带': 't-conveyor', '风机': 't-fan', '储罐': 't-tank'}

function get(type) { return types[type] }
function visualUrl(type) { return 'qrc:/page/visuals/' + types[type].visual + '.qml' }
