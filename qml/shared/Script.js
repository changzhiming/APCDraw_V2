.pragma library

//用户脚本的接口: GB.tag / GB.write / GB.openPage / GB.closePage

var engine = null       //运行引擎, 编辑器中为 null
var navigator = null    //运行界面
var automatic = 0

var missing = {}

function tag(name) {
    if(!engine) return undefined
    var item = engine.tag(name)
    if(item) return item.value
    if(!missing[name]) {
        missing[name] = true
        console.warn('标签不存在: ' + name)
    }
    return undefined
}
function unit(name) {
    var item = engine ? engine.tag(name) : null
    return item ? item.unit : ''
}
function level() { return engine ? engine.users.level : 3 }

//表达式只编译一次, 参数为 (GB, tag, value)
var compiled = {}
function expression(text) {
    if(!compiled[text]) compiled[text] = new Function('GB', 'tag', 'value', 'return (' + text + ')')
    return compiled[text]
}
function openPage(name) { if(navigator) navigator.openPage(name) }
function closePage(name) { if(navigator) navigator.closePage(name) }
function message(text) { if(navigator) navigator.showMessage(text) }

function write(name, value) {
    if(!engine) return false
    var error = engine.write(name, value, automatic > 0)
    if(error !== '') message(error)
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
