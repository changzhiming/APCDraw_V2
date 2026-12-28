.pragma library

//用户脚本的接口, 可用的函数见 README.md

var engine = null       //Runtime (运行引擎的界面接口), 编辑器中为 null
var navigator = null    //运行界面
var automatic = 0

var missing = {}

function find(name) {
    if(!engine) return null
    var item = engine.tag(name)
    if(!item && !missing[name]) {
        missing[name] = true
        console.warn('标签不存在: ' + name)
    }
    return item
}
//质量不正常时为 undefined
function tag(name) {
    var item = find(name)
    return item ? item.value : undefined
}
//正常, 等待数据, 通讯中断, 地址错误, 设备异常, 数据过期, 配置错误
function quality(name) {
    var item = find(name)
    return item ? item.quality : '配置错误'
}
//最近一次采集成功的时间 (Date), 从未成功为 undefined
function time(name) {
    var item = find(name)
    return item ? item.time : undefined
}
function unit(name) {
    var item = find(name)
    return item ? item.unit : ''
}
function level() { return engine ? engine.level : 3 }

//表达式只编译一次, 参数为 (GB, tag, value)
var compiled = {}
function expression(text) {
    if(!compiled[text]) compiled[text] = new Function('GB', 'tag', 'value', 'return (' + text + ')')
    return compiled[text]
}
function openPage(name) { if(navigator) navigator.openPage(name) }
function closePage(name) { if(navigator) navigator.closePage(name) }
function message(text) { if(navigator) navigator.showMessage(text) }

//弹出确认框, 确认后调用 action
function confirm(text, action) { if(navigator) navigator.confirm(text, action) }

//返回是否已提交. 设备应答后调用 done(是否成功, 错误原因); 没有 done 时失败会弹出提示
function write(name, value, done) {
    if(!engine) return false
    var error = done ? engine.write(name, value, automatic > 0, function(e) { done(e === '', e) })
                     : engine.write(name, value, automatic > 0)
    if(error !== '') {
        if(done) done(false, error)
        else message(error)
    }
    return error === ''
}

//定时/变量变化/报警等自动脚本写标签时不要求登录
function runAutomatic(script) {
    automatic++
    try { script() } finally { automatic-- }
}

//只检查语法, 不执行
function syntaxError(text) {
    try {
        new Function(text)
        return ''
    } catch (error) {
        return error.toString()
    }
}
