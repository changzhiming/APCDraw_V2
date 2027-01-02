pragma Singleton
import QtQuick
import App.Native 1.0
import "Schema.js" as Schema

//工程数据模型. 窗口由 Editor 管理; 设备, 变量, 报警, 用户, 图库在这里, 修改只在内存中, 和窗口一起保存
QtObject {
    readonly property string path: Store.path
    readonly property bool isOpen: path !== ''
    readonly property var kinds: ['device', 'tag', 'alarm', 'task', 'user', 'image']

    //{类别: 对象数组}. 修改时整体换成新对象, 不改动旧对象, 撤销时可以直接换回去
    property var config: ({device: [], tag: [], alarm: [], task: [], user: [], image: []})
    signal edited()

    function nameOf(kind, row) {
        return kind === 'page' ? row.pageInfo.pageName : kind === 'device' ? row.deviceName : row.name
    }
    function readStored(kind) {
        return Store.read(kind).map(function(text) { return JSON.parse(text) })
    }
    function load() {
        var next = {}
        kinds.forEach(function(kind) { next[kind] = readStored(kind) })
        config = next
    }
    function save(pages) {
        var all = {}
        kinds.concat('page').forEach(function(kind) {
            var rows = kind === 'page' ? pages : config[kind]
            all[kind] = {names: rows.map(function(row) { return nameOf(kind, row) }),
                         data: rows.map(function(row) { return JSON.stringify(row) })}
        })
        return Store.write(all)
    }

    //返回副本, 可以随意修改
    function readAll(kind) { return JSON.parse(JSON.stringify(config[kind])) }
    //整类替换; 编辑器附加的 _orig 不保存
    function writeAll(kind, rows) {
        var text = JSON.stringify(rows, function(key, value) { return key === '_orig' ? undefined : value })
        if(text === JSON.stringify(config[kind])) return
        var next = Object.assign({}, config)
        next[kind] = JSON.parse(text)
        config = next
        edited()
    }

    //检查窗口/设备名称. 返回错误信息, 空串表示可用
    function nameError(name, oldName, used) {
        if(!name || name.trim() === '') return '名称不能为空'
        return used.some(function(other) { return other !== oldName && other === name }) ? '名称已被使用' : ''
    }
    function uniqueName(base, used) {
        var index = 1
        while(nameError(base + index, '', used) !== '') index++
        return base + index
    }

    function deviceNames() {
        return config.device.map(function(d) { return d.deviceName })
    }
    function readDevice(name) {
        return readAll('device').filter(function(d) { return d.deviceName === name })[0] || {}
    }
    //新增或修改设备; oldName 为空表示新增. 改名时同步变量
    //同一串口的设备在总线上必须用相同参数, 一起更新
    function writeDevice(oldName, device) {
        var devices = readAll('device')
        var index = devices.map(function(d) { return d.deviceName }).indexOf(oldName)
        if(index < 0) devices.push(device)
        else devices[index] = device
        if(device.protocol === 'Modbus RTU') {
            devices.forEach(function(other) {
                if(other.protocol !== device.protocol || String(other.serialPort).toUpperCase() !== String(device.serialPort).toUpperCase()) return
                Schema.serialKeys.forEach(function(key) { other[key] = device[key] })
            })
        }
        writeAll('device', devices)
        if(oldName && oldName !== device.deviceName) {
            writeAll('tag', readAll('tag').map(function(tag) {
                return tag.device === oldName ? Object.assign(tag, {device: device.deviceName}) : tag
            }))
        }
    }
    function removeDevice(name) {
        writeAll('device', readAll('device').filter(function(d) { return d.deviceName !== name }))
    }
}
