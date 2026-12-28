pragma Singleton
import QtQuick 2.14
import App.Native 1.0

//工程数据模型. 类别: page, device, tag, alarm, user; 每类是一个对象数组
QtObject {
    readonly property string path: Store.path
    readonly property bool isOpen: path !== ''

    function nameOf(kind, row) {
        return kind === 'page' ? row.pageInfo.pageName : kind === 'device' ? row.deviceName : row.name
    }
    function readAll(kind) {
        return Store.read(kind).map(function(text) { return JSON.parse(text) })
    }
    //整类替换; 编辑器附加的 _orig 不写入
    function writeAll(kind, rows) {
        return Store.write(kind,
            rows.map(function(row) { return nameOf(kind, row) }),
            rows.map(function(row) {
                var copy = Object.assign({}, row)
                delete copy._orig
                return JSON.stringify(copy)
            }))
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
        return readAll('device').map(function(d) { return d.deviceName })
    }
    function readDevice(name) {
        return readAll('device').filter(function(d) { return d.deviceName === name })[0] || {}
    }
    //新增或修改设备; oldName 为空表示新增. 改名时同步标签
    function writeDevice(oldName, device) {
        var devices = readAll('device')
        var index = devices.map(function(d) { return d.deviceName }).indexOf(oldName)
        if(index < 0) devices.push(device)
        else devices[index] = device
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
