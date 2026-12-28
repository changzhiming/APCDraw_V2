import QtQuick 2.14
import QtQuick.Controls 2.14
import QtQuick.Layouts 1.14
import "../shared"
import "../shared/Schema.js" as Schema
import "../components"

AppDialog {
    id: root
    title: 'Modbus TCP 设备'
    iconName: 'device'
    width: 420
    height: 390

    property string originalName: ''    //空: 新增
    signal saved()

    function edit(name) {
        originalName = name
        var device = {}
        Schema.deviceFields.forEach(function(f) { if(f.key) device[f.key] = f.def })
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
        Project.writeDevice(originalName, {deviceName: data.deviceName, protocol: 'Modbus TCP', url: data.url,
            port: String(data.port), unitId: Number(data.unitId), timeout: Number(data.timeout),
            reconnect: Number(data.reconnect), wordOrder: data.wordOrder})
        saved()
        close()
    }

    contentItem: ColumnLayout {
        FormView {
            id: form
            Layout.fillWidth: true
            Layout.fillHeight: true
            live: true
            fields: Schema.deviceFields
        }
        Label { id: error; color: Theme.fault }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            AppButton { iconName: 'close'; text: '取消'; onClicked: root.close() }
            AppButton { iconName: 'check'; text: '保存'; primary: true; onClicked: root.submit() }
        }
    }
}
