.pragma library

//属性面板和表格编辑器的字段定义
//type   缺省为文本; number, color, combo, bool, password, script, image, states, condition, section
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
var scripts = [
    {key: 'pressJS', label: '点击时', type: 'script', hint: "GB.openPage('窗口名')"},
    {key: 'returnJS', label: '输入完成时', type: 'script'},
    {key: 'runJS', label: '定时执行', type: 'script'}
]
var events = [
    {key: 'changeJS', label: '变量变化时', type: 'script'},
    {key: 'doubleJS', label: '双击时', type: 'script'},
    {key: 'longPressJS', label: '长按时', type: 'script'}
]
var bindingKeys = ['tag', 'decimals', 'permission', 'writeMode', 'writeValue', 'confirm', 'writeMin', 'writeMax',
                   'targetPage', 'enableExpr', 'visibleWhen', 'blinkWhen']
        .concat(expressions.map(function(f) { return f.key }), events.map(function(f) { return f.key }))

function section(title, options) { return Object.assign({type: 'section', label: title}, options || {}) }

//多选时只给出各控件共有的属性
function controlFields(controls, props, tags, pages) {
    function shared(field) { return props.every(function(p) { return p.hasOwnProperty(field.key) }) }
    function all(type) { return controls.every(function(c) { return c.type === type }) }
    var binding = [
        {key: 'tag', label: '变量', type: 'combo', options: tags, editable: true, strict: true, hint: all('趋势图') ? '多个用分号分隔' : '未绑定'},
        {key: 'decimals', label: '小数位数', type: 'number', half: true, hint: '自动'},
        {key: 'permission', label: '操作权限', type: 'combo', options: permissions}
    ]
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
    if(props.every(function(p) { return p.hasOwnProperty('rules') })) states.push(
        {key: 'rules', label: all('状态文本') ? '按数值显示文字和颜色' : '按数值变色', type: 'states',
         columns: all('状态文本') ? ['text', 'color'] : ['color']})
    return [section('数据绑定')].concat(binding, states,
        [section('外观')], appearance.filter(shared),
        [section('位置和大小')], geo,
        [section('动画', {closed: true, count: true})], expressions,
        [section('脚本', {closed: true, count: true})], scripts.filter(shared), events)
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
    section('窗口脚本'),
    {key: 'enterJS', label: '进入窗口时', type: 'script'},
    {key: 'leaveJS', label: '离开窗口时', type: 'script'},
    {key: 'runJS', label: '定时执行', type: 'script'},
    {key: 'timerInterval', label: '执行周期', type: 'number', unit: 'ms'},
    {key: 'controlInterval', label: '控件周期', type: 'number', unit: 'ms'}
]

var deviceFields = [
    {key: 'deviceName', label: '名称'},
    section('连接'),
    {key: 'url', label: 'IP 地址', def: '127.0.0.1'},
    {key: 'port', label: '端口', def: '502', half: true},
    {key: 'unitId', label: 'Unit ID', def: 1, half: true},
    section('通讯参数'),
    {key: 'timeout', label: '超时', def: 1000, unit: 'ms', half: true},
    {key: 'reconnect', label: '重连间隔', def: 3000, unit: 'ms', half: true},
    {key: 'wordOrder', label: '字序', type: 'combo', options: ['高字在前', '低字在前'], def: '高字在前'}
]

function tagFields(devices) {
    var registers = {device: '*', area: ['输入寄存器', '保持寄存器'], type: ['Bool']}
    return [
        section('基本信息'),
        {key: 'name', label: '名称'},
        {key: 'alias', label: '别名'},
        {key: 'group', label: '分组', hint: '例如 一车间/锅炉'},
        {key: 'description', label: '描述'},
        {key: 'type', label: '数据类型', type: 'combo', def: 'UInt16',
         options: ['Bool', 'Byte', 'SByte', 'Int16', 'UInt16', 'Int32', 'UInt32', 'Int64', 'UInt64', 'Float', 'Double']},
        {key: 'access', label: '读写权限', type: 'combo', options: ['读写', '只读'], def: '读写'},
        section('数据来源'),
        {key: 'device', label: '设备', type: 'combo', options: [''].concat(devices), empty: '内存变量', def: devices[0] || ''},
        {key: 'area', label: '数据区', type: 'combo', options: ['线圈', '离散输入', '输入寄存器', '保持寄存器'], def: '保持寄存器', when: {device: '*'}},
        {key: 'address', label: '地址', def: '0', half: true, hint: '从 0 开始', when: {device: '*'}},
        {key: 'bit', label: '位', def: '0', half: true, hint: '0 - 15', when: registers},
        {key: 'period', label: '刷新周期', def: '1000', unit: 'ms', when: {device: '*'}},
        section('工程量'),
        {key: 'unit', label: '单位', half: true},
        {key: 'deadband', label: '死区', def: '0', half: true},
        {key: 'scale', label: '换算系数', def: '1', half: true},
        {key: 'offset', label: '换算偏移', def: '0', half: true},
        section('历史存储'),
        {key: 'history', label: '方式', type: 'combo', options: ['变化', '周期', '不存储'], def: '变化'},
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
    var ranges = {port: [1, 65535], unitId: [0, 255], timeout: [100, 60000], reconnect: [100, 600000]}
    for(var key in ranges) {
        var value = Number(device[key])
        if(!(value >= ranges[key][0] && value <= ranges[key][1])) return '端口/Unit ID/超时/重连间隔超出范围'
    }
    return ''
}

function checkTags(rows, devices) {
    var error = duplicate(rows)
    if(error) return error
    var numbers = ['address', 'bit', 'period', 'scale', 'offset', 'deadband', 'historyPeriod']
    for(var i = 0; i < rows.length; i++) {
        var row = rows[i]
        for(var n = 0; n < numbers.length; n++) {
            var value = row[numbers[n]]
            if(value !== undefined && value !== '' && isNaN(Number(value))) return row.name + ': 数值格式错误'
        }
        //这些字符在趋势图绑定和脚本里有特殊含义
        if(/[;；,，'"\\]/.test(row.name)) return row.name + ': 名称不能包含分号, 逗号, 引号或反斜杠'
        if(Number(row.scale) === 0 && row.scale !== '') return row.name + ': 换算系数不能为 0'
        if(row.device && devices.indexOf(row.device) < 0) return row.name + ': 设备不存在 (' + row.device + ')'
        if(!(Number(row.address || 0) >= 0 && Number(row.address || 0) <= 65535)) return row.name + ': 地址超出范围'
        if(!(Number(row.bit || 0) >= 0 && Number(row.bit || 0) <= 15)) return row.name + ': 位超出范围'
        if(row.device && (row.area === '线圈' || row.area === '离散输入') && row.type !== 'Bool')
            return row.name + ': 线圈/离散输入只能是 Bool'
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
