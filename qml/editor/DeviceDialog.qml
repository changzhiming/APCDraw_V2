import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.Native 1.0
import "../shared"
import "../shared/Schema.js" as Schema
import "../components"

AppDialog {
    id: root
    title: 'Modbus 设备'
    iconName: 'device'
    width: 420
    height: 470

    property string originalName: ''    //空: 新增

    function edit(name) {
        originalName = name
        var device = {}
        form.fields = Schema.deviceFields(System.serialPorts())
        form.fields.forEach(function(f) { if(f.key) device[f.key] = f.def })
        if(name) Object.assign(device, Project.readDevice(name))
        else device.deviceName = Project.uniqueName('设备', Project.deviceNames())
        error.text = ''
        form.load(device)
        open()
    }
    function submit() {
        var data = form.values
        error.text = Project.nameError(data.deviceName, originalName, Project.deviceNames()) || Schema.checkDevice(data)
        if(error.text !== '') return
        var device = {deviceName: data.deviceName, protocol: data.protocol, unitId: Number(data.unitId),
            timeout: Number(data.timeout), reconnect: Number(data.reconnect), wordOrder: data.wordOrder}
        if(data.protocol === 'Modbus RTU') {
            device.serialPort = String(data.serialPort).trim()
            Schema.serialKeys.forEach(function(key) { device[key] = data[key] })
        } else {
            device.url = data.url
            device.port = String(data.port)
        }
        Project.writeDevice(originalName, device)
        close()
    }

    contentItem: ColumnLayout {
        FormView {
            id: form
            Layout.fillWidth: true
            Layout.fillHeight: true
            live: true
        }
        Label { id: error; color: Theme.fault }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            AppButton { iconName: 'close'; text: '取消'; onClicked: root.close() }
            AppButton { iconName: 'check'; text: '确定'; primary: true; onClicked: root.submit() }
        }
    }
}
