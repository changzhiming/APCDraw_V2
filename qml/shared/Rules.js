.pragma library

//状态条件: 1, !=0, >50, >=50, <5, <=5, 10~20 (含两端), true, false

var number = '\\s*(-?\\d+(?:\\.\\d+)?)\\s*'
var range = new RegExp('^' + number + '[~～]' + number + '$')
var compare = new RegExp('^\\s*(>=|<=|!=|>|<|=)?' + number + '$')

//返回判断函数, 写法错误时返回 null
function parse(condition) {
    var text = String(condition).trim().replace(/^true$/i, '1').replace(/^false$/i, '0')
    var m = range.exec(text)
    if(m) {
        var low = Number(m[1]), high = Number(m[2])
        return function(v) { return v >= low && v <= high }
    }
    m = compare.exec(text)
    if(!m) return null
    var n = Number(m[2])
    switch(m[1]) {
    case '>': return function(v) { return v > n }
    case '>=': return function(v) { return v >= n }
    case '<': return function(v) { return v < n }
    case '<=': return function(v) { return v <= n }
    case '!=': return function(v) { return Math.abs(v - n) > 1e-6 }
    }
    return function(v) { return Math.abs(v - n) <= 1e-6 }
}

//条件写法错误时返回 undefined
function test(condition, value) {
    var f = parse(condition)
    return f ? f(value) : undefined
}

//从上到下第一个满足的规则, 没有则为 null. 给出 key 时跳过该项为空的规则
function match(rules, value, key) {
    for(var i = 0; i < rules.length; i++) {
        if((!key || rules[i][key]) && test(rules[i].when, value)) return rules[i]
    }
    return null
}
