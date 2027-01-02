.pragma library

//属性面板和表格编辑器的字段定义
//type   缺省为文本; number, color, combo, bool, password, script, image, states, condition, list, section
//half   占半行      unit  单位后缀     hint  占位提示    def  默认值
//when   显示条件 {字段: [允许的值]} 或 {字段: '*'} 表示非空
//empty  下拉框中空值的名称             strict 只允许选项内的变量名
//section 可带 closed (默认折叠) 和 count (显示已设置的数量)

var permissions = ['无限制', '操作员', '工程师', '管理员']

var appearance = [
    {key: 'text', label: '文字'},
    {key: 'imageSource', label: '默认图片', type: 'image'},
    {key: 'timeFormat', label: '时间格式', hint: 'yyyy-MM-dd hh:mm:ss'},
    {key: 'fontFamily', label: '字体', type: 'combo', fonts: true, editable: true},
    {key: 'fontSize', label: '字号', type: 'number', half: true, unit: 'px'},
    {key: 'fontBold', label: '加粗', type: 'bool', half: true},
    {key: 'color', label: '文字颜色', type: 'color'},
    {key: 'backgroundColor', label: '背景颜色', type: 'color'},
    {key: 'borderColor', label: '边框颜色', type: 'color'},
    {key: 'borderWidth', label: '边框宽度', type: 'number', half: true, unit: 'px'},
    {key: 'borderRadius', label: '圆角', type: 'number', half: true, unit: 'px'},
    {key: 'fillColor', label: '运行颜色', type: 'color'},
    {key: 'offColor', label: '停止颜色', type: 'color'},
    {key: 'minimum', label: '量程下限', type: 'number', half: true},
    {key: 'maximum', label: '量程上限', type: 'number', half: true},
    {key: 'sides', label: '边数', type: 'number', half: true},
    {key: 'range', label: '时间跨度', type: 'number', unit: '秒'}
]
var geometry = [
    {key: 'x', label: 'X', type: 'number', half: true},
    {key: 'y', label: 'Y', type: 'number', half: true},
    {key: 'width', label: '宽', type: 'number', half: true},
    {key: 'height', label: '高', type: 'number', half: true},
    {key: 'rotation', label: '旋转', type: 'number', half: true, unit: '°'},
    {key: 'opacity', label: '透明度', type: 'number', half: true, hint: '0 - 1'},
    {key: 'z', label: '层级', type: 'number', half: true}
]
var expressions = [
    {key: 'visibleExpr', label: '可见', code: true, hint: 'value > 0'},
    {key: 'colorExpr', label: '颜色', code: true, hint: "value > 50 ? 'red' : 'green'"},
    {key: 'xExpr', label: 'X 位置', code: true, hint: "tag('位置') * 2"},
    {key: 'yExpr', label: 'Y 位置', code: true},
    {key: 'rotationExpr', label: '旋转', code: true},
    {key: 'scaleExpr', label: '缩放', code: true},
    {key: 'opacityExpr', label: '透明度', code: true}
]
var bindingKeys = ['tag', 'showTag', 'decimals', 'permission', 'writeMode', 'writeValue', 'confirm', 'writeMin', 'writeMax',
                   'targetPage', 'enableExpr', 'visibleWhen', 'blinkWhen']
        .concat(expressions.map(function(f) { return f.key }))

function section(title, options) { return Object.assign({type: 'section', label: title}, options || {}) }

//多选时只给出各控件共有的属性
function controlFields(controls, props, tags, pages) {
    function shared(field) { return props.every(function(p) { return p.hasOwnProperty(field.key) }) }
    function all(type) { return controls.every(function(c) { return c.type === type }) }
    var binding = [
        {key: 'tag', label: all('按钮') ? '触发变量' : '变量', type: 'combo', options: tags, editable: true, strict: true,
         hint: all('趋势图') ? '多个用分号分隔' : all('按钮') ? '点击时写入' : '未绑定'},
        {key: 'decimals', label: '小数位数', type: 'number', half: true, hint: '自动'},
        {key: 'permission', label: '操作权限', type: 'combo', options: permissions}
    ]
    if(all('按钮')) binding.unshift({key: 'showTag', label: '显示变量', type: 'combo', options: tags, editable: true, strict: true, hint: '不显示'})
    var range = [{key: 'writeMin', label: '写入下限', type: 'number', half: true, hint: '不限'},
                 {key: 'writeMax', label: '写入上限', type: 'number', half: true, hint: '不限'}]
    if(all('按钮')) binding = binding.concat([
        {key: 'writeMode', label: '点击写入', type: 'combo', options: ['取反', '置1', '置0', '点动', '写值', '加', '减']},
        {key: 'writeValue', label: '写入的值', when: {writeMode: ['写值']}},
        {key: 'writeValue', label: '每次增减', type: 'number', hint: '1', when: {writeMode: ['加', '减']}}],
        range.map(function(f) { return Object.assign({when: {writeMode: ['加', '减']}}, f) }),
        [{key: 'confirm', label: '操作确认', type: 'bool', when: {writeMode: ['取反', '置1', '置0', '写值', '加', '减']}},
         {key: 'targetPage', label: '打开窗口', type: 'combo', options: [''].concat(pages), empty: '不跳转'}])
    else if(all('输入')) binding = binding.concat(range, [{key: 'confirm', label: '操作确认', type: 'bool'}])
    else if(all('开关') || all('滑块') || all('下拉选择')) binding.push({key: 'confirm', label: '操作确认', type: 'bool'})
    if(['按钮', '开关', '输入', '滑块', '下拉选择'].some(all))
        binding.push({key: 'enableExpr', label: '允许操作', code: true, hint: "tag('手动') == 1"})

    var geo = controls.length > 1 ? geometry.filter(function(f) { return f.key !== 'x' && f.key !== 'y' }) : geometry
    var states = []
    if(all('图片')) states.push(section('状态图片'),
        {key: 'stateImages', label: '按数值切换, 从上到下先满足的生效', type: 'states', columns: ['image']},
        {key: 'badImage', label: '无效时', type: 'image'})
    if(all('下拉选择')) states.push(section('选项'),
        {key: 'options', label: '写入的值和显示的文字', type: 'states', columns: ['text']})
    states.push(section('状态规则'),
        {key: 'visibleWhen', label: '显示条件', type: 'condition', hint: '值满足时显示'},
        {key: 'blinkWhen', label: '闪烁条件', type: 'condition', hint: '例如 >80'})
    //输入框显示的是变量值, 不换文字
    var textRules = !controls.some(function(c) { return c.type === '输入' })
    if(props.every(function(p) { return p.hasOwnProperty('rules') })) states.push(
        {key: 'rules', label: textRules ? '按数值显示文字和颜色' : '按数值变色', type: 'states',
         columns: textRules ? ['text', 'color'] : ['color']})
    return [section('数据绑定')].concat(binding, states,
        [section('外观')], appearance.filter(shared),
        [section('位置和大小')], geo,
        [section('动画', {closed: true, count: true})], expressions)
}

var pageFields = [
    section('窗口'),
    {key: 'pageName', label: '名称'},
    {key: 'windowType', label: '类型', type: 'combo', options: ['嵌入式窗口', '弹出式窗口', '侧边栏窗口']},
    {key: 'permission', label: '访问权限', type: 'combo', options: permissions},
    {key: 'windowWidth', label: '宽', type: 'number', half: true},
    {key: 'windowHeight', label: '高', type: 'number', half: true},
    section('外观'),
    {key: 'backgroundColor', label: '背景颜色', type: 'color'},
    {key: 'backgroundImage', label: '背景图片', type: 'image'},
    {key: 'borderColor', label: '边框颜色', type: 'color'},
    {key: 'borderWidth', label: '边框宽度', type: 'number', half: true, unit: 'px'},
    {key: 'borderRadius', label: '圆角', type: 'number', half: true, unit: 'px'},
    section('刷新'),
    {key: 'refreshInterval', label: '刷新周期', type: 'number', unit: 'ms', hint: '50 - 60000'}
]

var serialKeys = ['baudRate', 'dataBits', 'parity', 'stopBits']

function deviceFields(ports) {
    var tcp = {protocol: ['Modbus TCP']}, rtu = {protocol: ['Modbus RTU']}
    return [
        {key: 'deviceName', label: '名称'},
        section('连接'),
        {key: 'protocol', label: '协议', type: 'combo', options: ['Modbus TCP', 'Modbus RTU'], def: 'Modbus TCP'},
        {key: 'url', label: 'IP 地址', def: '127.0.0.1', when: tcp},
        {key: 'port', label: '端口', def: '502', half: true, when: tcp},
        {key: 'serialPort', label: '串口', type: 'combo', options: ports, def: ports[0] || '', editable: true, hint: '例如 COM3', when: rtu},
        {key: 'baudRate', label: '波特率', type: 'combo', options: ['1200', '2400', '4800', '9600', '19200', '38400', '57600', '115200'], def: '9600', half: true, when: rtu},
        {key: 'dataBits', label: '数据位', type: 'combo', options: ['7', '8'], def: '8', half: true, when: rtu},
        {key: 'parity', label: '校验', type: 'combo', options: ['无', '奇', '偶'], def: '无', half: true, when: rtu},
        {key: 'stopBits', label: '停止位', type: 'combo', options: ['1', '2'], def: '1', half: true, when: rtu},
        {key: 'unitId', label: 'Unit ID', def: 1, half: true},
        section('通讯参数'),
        {key: 'timeout', label: '超时', def: 1000, unit: 'ms', half: true},
        {key: 'reconnect', label: '重连间隔', def: 3000, unit: 'ms', half: true},
        {key: 'wordOrder', label: '字序', type: 'combo', options: ['高字在前', '低字在前'], def: '高字在前'}
    ]
}

//公式中的 {名称} 引用; {值} 为设备原始值 (显示公式) 或写入值 (写入公式)
var reference = /\{([^{}]*)\}/g
function formulaRefs(text) {
    return (String(text || '').match(reference) || []).map(function(m) { return m.slice(1, -1).trim() })
}
function formulaError(text) {
    if(!String(text || '').trim()) return ''
    try { new Function('return (' + String(text).replace(reference, '(0)') + '\n)') }
    catch(error) { return '公式写法错误' }
    return ''
}
function renameInFormula(text, from, to) {
    return String(text).replace(reference, function(match, name) { return name.trim() === from ? '{' + to + '}' : match })
}
function renameAllInFormula(text, renamed) {
    return text && String(text).replace(reference, function(match, name) {
        name = name.trim()
        return renamed.hasOwnProperty(name) ? '{' + renamed[name] + '}' : match
    })
}
//旧工程的换算系数和偏移, 转成公式
function upgradeTag(row) {
    var scale = Number(row.scale) || 1, offset = Number(row.offset) || 0
    var result = Object.assign({}, row)
    delete result.scale
    delete result.offset
    delete result.alias
    if(row.device && row.type !== 'Bool' && !row.readExpr && !row.writeExpr && (scale !== 1 || offset !== 0)) {
        var times = scale !== 1, plus = offset !== 0
        result.readExpr = '{值}' + (times ? ' * ' + scale : '') + (plus ? ' + ' + offset : '')
        var raw = plus ? '{值} - ' + (offset < 0 ? '(' + offset + ')' : offset) : '{值}'
        result.writeExpr = times ? (plus ? '(' + raw + ')' : raw) + ' / ' + scale : raw
    }
    return result
}

//names: 返回当前所有变量名, 供公式里选择
function tagFields(devices, names) {
    var registers = {device: '*', area: ['输入寄存器', '保持寄存器'], type: ['Bool']}
    return [
        section('基本信息'),
        {key: 'name', label: '名称'},
        {key: 'group', label: '分组', hint: '例如 一车间/锅炉'},
        {key: 'description', label: '描述'},
        {key: 'type', label: '数据类型', type: 'combo', def: 'UInt16',
         options: ['Bool', 'Byte', 'SByte', 'Int16', 'UInt16', 'Int32', 'UInt32', 'Int64', 'UInt64', 'Float', 'Double']},
        {key: 'access', label: '读写权限', type: 'combo', options: ['读写', '只读'], def: '读写'},
        section('数据来源'),
        {key: 'device', label: '设备', type: 'combo', options: [''].concat(devices), empty: '内存变量', def: devices[0] || ''},
        {key: 'retain', label: '退出保存', type: 'bool', when: {device: ['']}},
        {key: 'area', label: '数据区', type: 'combo', options: ['线圈', '离散输入', '输入寄存器', '保持寄存器'], def: '保持寄存器', when: {device: '*'}},
        {key: 'address', label: '地址', def: '0', half: true, hint: '从 0 开始', when: {device: '*'}},
        {key: 'bit', label: '位', def: '0', half: true, hint: '0 - 15', when: registers},
        {key: 'period', label: '刷新周期', def: '1000', unit: 'ms', when: {device: '*'}},
        section('工程量'),
        {key: 'unit', label: '单位', half: true},
        {key: 'deadband', label: '死区', def: '0', half: true},
        {key: 'readExpr', label: '显示公式 (留空则显示原始值)', type: 'formula', hint: '例如 {值} * 0.1', self: '设备原始值', names: names},
        {key: 'writeExpr', label: '写入公式 (设置了显示公式时必填)', type: 'formula', hint: '例如 {值} / 0.1', self: '输入的值', names: names, when: {device: '*'}},
        section('历史存储'),
        {key: 'history', label: '方式', type: 'combo', options: ['变化', '周期', '不存储'], def: '不存储'},
        {key: 'historyPeriod', label: '存储周期', def: '1000', unit: 'ms', when: {history: ['周期']}}
    ]
}
//表格列: fill 列分配剩余宽度
var tagColumns = [
    {key: 'name', label: '名称', width: 130, fill: true},
    {key: 'type', label: '类型', width: 64},
    {key: 'device', label: '设备', width: 90, empty: '内存变量'},
    {key: 'area', label: '数据区', width: 84, needs: 'device'},
    {key: 'address', label: '地址', width: 56, needs: 'device'},
    {key: 'period', label: '周期 ms', width: 64, needs: 'device'},
    {key: 'unit', label: '单位', width: 54},
    {key: 'description', label: '描述', width: 90, fill: true}
]

function alarmFields(tags) {
    return [
        section('报警条件'),
        {key: 'name', label: '名称'},
        {key: 'tag', label: '变量', type: 'combo', options: tags, def: tags[0] || '', editable: true, strict: true},
        {key: 'type', label: '类型', type: 'combo', options: ['高高限', '高限', '低限', '低低限', '状态'], def: '高限'},
        {key: 'limit', label: '限值', def: '0', half: true},
        {key: 'deadband', label: '回差', def: '0', half: true},
        section('报警内容'),
        {key: 'level', label: '等级', type: 'combo', options: ['紧急', '严重', '一般', '提示'], def: '一般'},
        {key: 'message', label: '内容'},
        {key: 'script', label: '报警产生时执行', type: 'script'}
    ]
}
var alarmColumns = [
    {key: 'name', label: '名称', width: 120, fill: true},
    {key: 'tag', label: '变量', width: 120, fill: true},
    {key: 'type', label: '类型', width: 70},
    {key: 'limit', label: '限值', width: 70},
    {key: 'level', label: '等级', width: 60},
    {key: 'message', label: '内容', width: 120, fill: true}
]

var userFields = [
    section('用户'),
    {key: 'name', label: '用户名'},
    {key: 'role', label: '角色', type: 'combo', options: ['管理员', '工程师', '操作员', '访客'], def: '操作员'},
    {key: 'password', label: '密码', type: 'password', hint: '留空表示不修改'}
]
var userColumns = [
    {key: 'name', label: '用户名', width: 160, fill: true},
    {key: 'role', label: '角色', width: 160, fill: true}
]

function duplicate(rows) {
    var seen = Object.create(null)
    for(var i = 0; i < rows.length; i++) {
        var name = String(rows[i].name || '').trim()
        if(name === '') return '名称不能为空'
        if(seen[name]) return '名称重复: ' + name
        seen[name] = true
    }
    return ''
}

function checkDevice(device) {
    var rtu = device.protocol === 'Modbus RTU'
    var ranges = {unitId: rtu ? [1, 247] : [0, 255], timeout: [100, 60000], reconnect: [100, 600000]}
    if(!rtu) ranges.port = [1, 65535]
    for(var key in ranges) {
        var value = Number(device[key])
        if(!(value >= ranges[key][0] && value <= ranges[key][1])) return '端口/Unit ID/超时/重连间隔超出范围'
    }
    if(rtu && !String(device.serialPort || '').trim()) return '请填写串口'
    return ''
}

function checkTags(rows, devices) {
    var error = duplicate(rows)
    if(error) return error
    var numbers = ['address', 'bit', 'period', 'deadband', 'historyPeriod']
    var byName = Object.create(null)
    rows.forEach(function(row) { byName[row.name] = row })
    //显示公式经过若干变量又引用到自己
    function circular(start) {
        var pending = formulaRefs(byName[start].readExpr), seen = Object.create(null)
        while(pending.length) {
            var name = pending.pop()
            if(name === start) return true
            if(!seen[name] && byName[name]) {
                seen[name] = true
                pending = pending.concat(formulaRefs(byName[name].readExpr))
            }
        }
        return false
    }
    for(var i = 0; i < rows.length; i++) {
        var row = rows[i]
        for(var n = 0; n < numbers.length; n++) {
            var value = row[numbers[n]]
            if(value !== undefined && value !== '' && isNaN(Number(value))) return row.name + ': 数值格式错误'
        }
        //这些字符在趋势图绑定, 脚本和公式里有特殊含义
        if(/[;；,，'"\\{}]/.test(row.name)) return row.name + ': 名称不能包含分号, 逗号, 引号, 花括号或反斜杠'
        if(row.name === '值') return '名称不能是"值", 公式里用它表示本变量'
        var formulas = [['readExpr', '显示公式'], ['writeExpr', '写入公式']]
        for(var f = 0; f < formulas.length; f++) {
            var text = row[formulas[f][0]], title = row.name + ': ' + formulas[f][1]
            if(formulaError(text)) return title + '写法错误'
            var unknown = formulaRefs(text).filter(function(name) { return name !== '值' && !byName[name] })
            if(unknown.length) return title + '引用了不存在的变量 ' + unknown[0]
        }
        if(!row.device && formulaRefs(row.readExpr).indexOf('值') >= 0) return row.name + ': 内存变量没有原始值, 显示公式里不能用 {值}'
        if(circular(row.name)) return row.name + ': 显示公式循环引用'
        if(row.device && row.access !== '只读' && row.area !== '输入寄存器' && row.area !== '离散输入'
                && String(row.readExpr || '').trim() && !String(row.writeExpr || '').trim())
            return row.name + ': 请填写写入公式, 或把读写权限改为只读'
        if(row.device && devices.indexOf(row.device) < 0) return row.name + ': 设备不存在 (' + row.device + ')'
        if(!(Number(row.address || 0) >= 0 && Number(row.address || 0) <= 65535)) return row.name + ': 地址超出范围'
        if(!(Number(row.bit || 0) >= 0 && Number(row.bit || 0) <= 15)) return row.name + ': 位超出范围'
        if(row.device && (row.area === '线圈' || row.area === '离散输入') && row.type !== 'Bool')
            return row.name + ': 线圈/离散输入只能是 Bool'
    }
    return ''
}

//后台任务. 条件和写入都是不限条数的列表 (JSON 文本), 值可以是数字或公式
function taskFields(tags) {
    function names() { return tags }
    var values = tags.map(function(name) { return '{' + name + '}' })
    return [
        section('任务'),
        {key: 'name', label: '名称'},
        {key: 'state', label: '状态', type: 'combo', options: ['启用', '停用'], def: '启用', half: true},
        {key: 'period', label: '检测周期', def: '1000', unit: 'ms', half: true},
        section('条件'),
        {key: 'conditions', label: '不加条件则一直成立', type: 'list', add: '添加条件', def: '[{"tag":"","compare":"大于","value":""}]', columns: [
            {key: 'tag', label: '变量', options: tags, editable: true, strict: true, hint: '选择变量'},
            {key: 'compare', label: '比较', width: 92, options: compares, def: '大于'},
            {key: 'value', label: '数值或变量', options: values, editable: true, hint: '例如 100'}]},
        {key: 'join', label: '多个条件', type: 'combo', options: ['全部满足', '任一满足'], def: '全部满足'},
        {key: 'deadband', label: '回差', def: '0', half: true},
        {key: 'hold', label: '持续时间', def: '0', unit: 'ms', half: true},
        {key: 'extra', label: '附加条件公式 (可留空)', type: 'formula', hint: '例如 {温度} - {设定} > 5', names: names},
        section('写入'),
        {key: 'mode', label: '方式', type: 'combo', options: ['满足时执行一次', '满足期间保持', '每个周期都写'], def: '满足时执行一次'},
        {key: 'actions', label: '条数不限, 值可以是数字或公式', type: 'list', add: '添加写入', def: '[{"tag":"","on":"","off":""}]', columns: [
            {key: 'tag', label: '变量', options: tags, editable: true, strict: true, hint: '选择变量'},
            {key: 'on', label: '满足时写', options: values, editable: true, hint: '例如 1'},
            {key: 'off', label: '恢复时写', options: values, editable: true, hint: '不写'}]}
    ]
}
var compares = ['大于', '大于等于', '小于', '小于等于', '等于', '不等于']
var taskColumns = [
    {key: 'name', label: '名称', width: 100, fill: true},
    {key: 'state', label: '状态', width: 54},
    {key: 'period', label: '周期 ms', width: 64},
    {key: 'conditions', label: '条件', width: 180, fill: true, text: conditionText},
    {key: 'actions', label: '写入', width: 180, fill: true, text: actionText}
]
//格式不对时返回 null
function parseList(text) {
    try {
        var list = JSON.parse(text || '[]')
        return Array.isArray(list) ? list : null
    } catch(error) { return null }
}
function conditionText(task) {
    var parts = (parseList(task.conditions) || []).map(function(c) { return c.tag + ' ' + c.compare + ' ' + c.value })
    if(String(task.extra || '').trim()) parts.push(task.extra)
    return parts.join(task.join === '任一满足' ? ' 或 ' : ' 且 ') || '一直成立'
}
function actionText(task) {
    return (parseList(task.actions) || []).map(function(a) { return a.tag + ' = ' + a.on }).join(', ')
}
function taskFormulas(task) {
    var list = [task.extra]
    ;(parseList(task.conditions) || []).forEach(function(c) { list.push(c.value) })
    ;(parseList(task.actions) || []).forEach(function(a) { list.push(a.on, a.off) })
    return list
}
//任务用到的所有变量
function taskTags(task) {
    var names = (parseList(task.conditions) || []).concat(parseList(task.actions) || []).map(function(row) { return row.tag })
    taskFormulas(task).forEach(function(text) { names = names.concat(formulaRefs(text)) })
    return names
}
function renameInTask(task, renamed) {
    ;['conditions', 'actions'].forEach(function(key) {
        task[key] = JSON.stringify((parseList(task[key]) || []).map(function(row) {
            if(renamed.hasOwnProperty(row.tag)) row.tag = renamed[row.tag]
            ;['value', 'on', 'off'].forEach(function(k) { if(row[k]) row[k] = renameAllInFormula(row[k], renamed) })
            return row
        }))
    })
    task.extra = renameAllInFormula(task.extra, renamed)
    return task
}

function checkTasks(rows, tags) {
    var error = duplicate(rows)
    if(error) return error
    var byName = Object.create(null)
    tags.forEach(function(tag) { byName[tag.name] = tag })
    function blank(text) { return String(text === undefined ? '' : text).trim() === '' }
    for(var i = 0; i < rows.length; i++) {
        var row = rows[i], conditions = parseList(row.conditions), actions = parseList(row.actions)
        if(!conditions || !actions) return row.name + ': 条件或写入的格式错误'
        if(['deadband', 'hold', 'period'].some(function(key) { return isNaN(Number(row[key] || 0)) })) return row.name + ': 数值格式错误'
        if(Number(row.period) < 50) return row.name + ': 检测周期不能小于 50 ms'
        for(var c = 0; c < conditions.length; c++) {
            var condition = conditions[c], place = row.name + ': 第 ' + (c + 1) + ' 个条件'
            if(!condition.tag) return place + '请选择变量, 不需要就删掉这一行'
            if(!byName[condition.tag]) return place + '的变量不存在 ' + condition.tag
            if(compares.indexOf(condition.compare) < 0) return place + '的比较方式错误'
            if(blank(condition.value)) return place + '请填写数值'
        }
        for(var n = 0; n < actions.length; n++) {
            var action = actions[n], target = byName[action.tag]
            if(!action.tag) return row.name + ': 第 ' + (n + 1) + ' 个写入请选择变量, 不需要就删掉这一行'
            if(!target) return row.name + ': 写入的变量不存在 ' + action.tag
            if(target.access === '只读' || (target.device && (target.area === '输入寄存器' || target.area === '离散输入'))) return row.name + ': ' + action.tag + ' 是只读变量'
            if(!target.device && !blank(target.readExpr)) return row.name + ': ' + action.tag + ' 是公式计算的变量, 不能写入'
            if(blank(action.on)) return row.name + ': 请填写 ' + action.tag + ' 满足时写入的值'
        }
        if(!actions.length) return row.name + ': 请至少添加一个写入'
        var formulas = taskFormulas(row)
        for(var f = 0; f < formulas.length; f++) {
            if(formulaError(formulas[f])) return row.name + ': 写法错误 ' + formulas[f]
            var unknown = formulaRefs(formulas[f]).filter(function(name) { return !byName[name] })
            if(unknown.length) return row.name + ': 引用了不存在的变量 ' + unknown[0]
            //漏写花括号的变量名
            if(!blank(formulas[f]) && byName[String(formulas[f]).trim()]) return row.name + ': 变量要加花括号, 写成 {' + String(formulas[f]).trim() + '}'
        }
    }
    return ''
}

function checkAlarms(rows) {
    var error = duplicate(rows)
    if(error) return error
    for(var i = 0; i < rows.length; i++) {
        if(!rows[i].tag) return rows[i].name + ': 未选择变量'
        if(isNaN(Number(rows[i].limit)) || isNaN(Number(rows[i].deadband || 0))) return rows[i].name + ': 数值格式错误'
    }
    return ''
}

function checkUsers(rows) {
    var error = duplicate(rows)
    if(error) return error
    for(var i = 0; i < rows.length; i++) {
        if(!rows[i].password && !rows[i].hash) return rows[i].name + ': 请设置密码'
    }
    if(rows.length && !rows.some(function(r) { return r.role === '管理员' })) return '至少需要一个管理员'
    return ''
}
