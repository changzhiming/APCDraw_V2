import QtQuick 2.14
import QtQuick.Controls 2.14
import "../shared"
import "../shared/Registry.js" as Registry
import "../components"

//左侧: 窗口列表, 设备列表, 控件库
Item {
    id: root
    property var editor
    property var devices: []
    signal editDevice(string name)
    signal deleteDevice(string name)

    function refreshDevices() { devices = Project.isOpen ? Project.deviceNames() : [] }
    function copyDevice(name) {
        var copy = Project.readDevice(name)
        copy.deviceName = Project.uniqueName(name, devices)
        Project.writeDevice('', copy)
        refreshDevices()
    }

    Panel {
        id: windows
        title: '窗口'
        iconName: 'window'
        width: parent.width
        height: Math.max(100, (parent.height - library.height) * 0.6)
        tools: ToolBtn { iconName: 'add'; tip: '新建窗口'; enabled: Project.isOpen; implicitHeight: 26; onClicked: editor.addPage() }

        ListView {
            anchors.fill: parent
            model: editor.pages
            ScrollBar.vertical: ScrollBar {}
            delegate: ListRow {
                width: parent ? parent.width : 0
                iconName: 'window'
                text: modelData.pageName
                selected: modelData === editor.current
                onClicked: editor.show(modelData)
                ToolBtn { iconName: 'copy'; tip: '复制窗口'; implicitHeight: 26; onClicked: editor.copyPage(modelData) }
                ToolBtn { iconName: 'delete'; tip: '删除窗口'; implicitHeight: 26; onClicked: editor.removePage(modelData) }
            }
        }
    }
    Panel {
        title: '设备 (Modbus TCP)'
        iconName: 'device'
        anchors.top: windows.bottom
        anchors.bottom: library.top
        width: parent.width
        tools: ToolBtn { iconName: 'add'; tip: '新建设备'; enabled: Project.isOpen; implicitHeight: 26; onClicked: root.editDevice('') }

        ListView {
            anchors.fill: parent
            model: root.devices
            ScrollBar.vertical: ScrollBar {}
            delegate: ListRow {
                width: parent ? parent.width : 0
                iconName: 'device'
                text: modelData
                onClicked: root.editDevice(modelData)
                ToolBtn { iconName: 'edit'; tip: '编辑设备'; implicitHeight: 26; onClicked: root.editDevice(modelData) }
                ToolBtn { iconName: 'copy'; tip: '复制设备'; implicitHeight: 26; onClicked: root.copyDevice(modelData) }
                ToolBtn { iconName: 'delete'; tip: '删除设备'; implicitHeight: 26; onClicked: root.deleteDevice(modelData) }
            }
        }
    }
    Panel {
        id: library
        title: '控件库'
        iconName: 't-rect'
        anchors.bottom: parent.bottom
        width: parent.width
        height: Math.min(column.implicitHeight + 46, parent.height * 0.68)

        ScrollView {
            id: scroll
            anchors.fill: parent
            anchors.margins: 6
            contentWidth: availableWidth
            clip: true
            Column {
                id: column
                width: scroll.availableWidth
                spacing: 4
                ToolBtn {
                    width: parent.width
                    iconName: 'pointer'
                    text: '选择'
                    checked: editor.tool === ''
                    onClicked: editor.tool = ''
                }
                Repeater {
                    model: Registry.groups
                    Column {
                        width: column.width
                        spacing: 2
                        Label { text: modelData.title; color: Theme.dim; font.pixelSize: 12 }
                        Grid {
                            id: grid
                            columns: 4
                            Repeater {
                                model: modelData.types
                                ToolBtn {
                                    width: column.width / 4
                                    height: 46
                                    iconName: Registry.icons[modelData]
                                    text: modelData
                                    font.pixelSize: 11
                                    spacing: 2
                                    display: AbstractButton.TextUnderIcon
                                    checked: editor.tool === modelData
                                    onClicked: editor.tool = modelData
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
