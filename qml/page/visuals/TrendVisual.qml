import QtQuick 2.14
import Qt.labs.platform 1.1
import QtQuick.Controls 2.14
import "../../shared"
import "../../shared/Script.js" as GB
import "../../components"

//实时/历史趋势: 绑定多个标签用分号分隔; 滚轮缩放, 拖动平移, 悬停显示游标值
Rectangle {
    id: root
    property var control
    property double endTime: 0          //0 表示跟随当前时间
    property var series: []
    property double shownEnd: 0
    readonly property int span: control.range
    readonly property var tags: (control.binding.tag || '').split(/[;；,，]/).map(function(s) { return s.trim() }).filter(function(s) { return s !== '' })
    readonly property var colors: ['#1769c4', '#dc2626', '#16a34a', '#d97706', '#7c3aed', '#0891b2']

    color: Theme.field
    border.color: Theme.border
    radius: Theme.radius

    //查询是异步的, 上一次没返回时只记下还要再查一次
    property bool querying: false
    property bool queryAgain: false

    function refresh() {
        if(control.live && GB.engine) {
            shownEnd = endTime > 0 ? endTime : Date.now()
            if(querying) {
                queryAgain = true
            } else {
                querying = true
                GB.engine.history(tags, shownEnd - span * 1000, shownEnd, 600, function(result) {
                    series = result
                    querying = false
                    canvas.requestPaint()
                    if(queryAgain) { queryAgain = false; refresh() }
                })
            }
        }
        canvas.requestPaint()
    }
    function timeText(t) { return Qt.formatDateTime(new Date(t), span > 86400 ? 'MM-dd hh:mm' : 'hh:mm:ss') }

    onTagsChanged: refresh()
    onSpanChanged: refresh()
    onEndTimeChanged: refresh()

    Timer { interval: 1000; repeat: true; running: root.control.live && root.control.visible && root.endTime === 0; triggeredOnStart: true; onTriggered: root.refresh() }

    Canvas {
        id: canvas
        anchors.fill: parent
        anchors.margins: 4
        anchors.bottomMargin: root.control.runMode ? 36 : 4
        readonly property int plotLeft: 55
        readonly property int plotBottom: 18
        readonly property int plotTop: 20
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        onPaint: {
            var c = getContext('2d')
            c.reset()
            var left = plotLeft, top = plotTop
            var pw = width - left - 8, ph = height - top - plotBottom
            if(pw <= 0 || ph <= 0) return
            var end = root.shownEnd || Date.now(), start = end - root.span * 1000
            var min = Infinity, max = -Infinity
            root.series.forEach(function(points) {
                points.forEach(function(p) { if(p[1] !== undefined && p[1] !== null) { min = Math.min(min, p[1]); max = Math.max(max, p[1]) } })
            })
            if(min > max) { min = 0; max = 100 }
            if(min === max) { min -= 1; max += 1 }
            var pad = (max - min) * 0.05
            min -= pad; max += pad
            function px(t) { return left + pw * (t - start) / (end - start) }
            function py(v) { return top + ph * (max - v) / (max - min) }

            c.font = '11px sans-serif'
            c.strokeStyle = '#e5e9ef'
            c.fillStyle = '#6b7280'
            for(var i = 0; i <= 4; i++) {
                var y = top + ph * i / 4, x = left + pw * i / 4
                c.beginPath(); c.moveTo(left, y); c.lineTo(left + pw, y); c.moveTo(x, top); c.lineTo(x, top + ph); c.stroke()
                c.textAlign = 'right'; c.fillText((max - (max - min) * i / 4).toFixed(1), left - 4, y + 4)
                c.textAlign = i === 0 ? 'left' : i === 4 ? 'right' : 'center'
                c.fillText(root.timeText(start + (end - start) * i / 4), x, height - 4)
            }

            var cursor = mouse.containsMouse && !mouse.pressed && mouse.mouseX >= left ? start + (end - start) * (mouse.mouseX - left) / pw : 0
            var legend = left
            c.textAlign = 'left'
            root.tags.forEach(function(name, index) {
                var points = root.series[index] || []
                var color = root.colors[index % root.colors.length]
                c.strokeStyle = color
                c.lineWidth = 1.5
                c.beginPath()
                var last = null, atCursor = null
                //阶梯线: 数值保持到下一个采样点
                points.forEach(function(p) {
                    var valid = p[1] !== undefined && p[1] !== null
                    if(last !== null) c.lineTo(px(p[0]), py(last))
                    if(valid) { if(last === null) c.moveTo(px(p[0]), py(p[1])); else c.lineTo(px(p[0]), py(p[1])) }
                    last = valid ? p[1] : null
                    if(cursor && p[0] <= cursor) atCursor = last
                })
                if(last !== null) c.lineTo(px(Math.min(end, Date.now())), py(last))
                c.stroke()
                var caption = name + (cursor && atCursor !== null ? ': ' + Math.round(atCursor * 1000) / 1000 : '')
                c.fillStyle = color
                c.fillText(caption, legend, 13)
                legend += c.measureText(caption).width + 16
            })
            if(cursor) {
                c.strokeStyle = '#6b7280'; c.lineWidth = 1
                c.beginPath(); c.moveTo(mouse.mouseX, top); c.lineTo(mouse.mouseX, top + ph); c.stroke()
                c.fillStyle = '#1f2937'; c.textAlign = 'right'
                c.fillText(Qt.formatDateTime(new Date(cursor), 'MM-dd hh:mm:ss'), width - 8, 13)
            }
            if(root.tags.length === 0) { c.fillStyle = '#6b7280'; c.textAlign = 'center'; c.fillText('趋势图: 请绑定标签', width / 2, height / 2) }
        }

        MouseArea {
            id: mouse
            anchors.fill: parent
            enabled: root.control.runMode
            hoverEnabled: true
            property real lastX
            onPressed: lastX = mouseX
            onPositionChanged: {
                if(pressed) {
                    var shift = (lastX - mouseX) / Math.max(1, canvas.width - canvas.plotLeft) * root.span * 1000
                    lastX = mouseX
                    root.endTime = Math.min(Date.now(), root.shownEnd + shift)
                }
                canvas.requestPaint()
            }
            onExited: canvas.requestPaint()
            onWheel: root.control.range = Math.max(10, Math.min(31 * 86400, Math.round(root.span * (wheel.angleDelta.y > 0 ? 0.8 : 1.25))))
        }
    }

    Row {
        anchors.bottom: parent ? parent.bottom : undefined
        anchors.right: parent ? parent.right : undefined
        anchors.margins: 3
        spacing: 4
        visible: root.control.runMode
        AppField { id: from; width: 160; font.pixelSize: 12; placeholderText: '起 yyyy-MM-dd hh:mm' }
        AppField { id: to; width: 160; font.pixelSize: 12; placeholderText: '止 yyyy-MM-dd hh:mm' }
        AppButton {
            iconName: 'search'; text: '查询'
            onClicked: {
                var a = Date.fromLocaleString(Qt.locale(), from.text, 'yyyy-MM-dd hh:mm')
                var b = Date.fromLocaleString(Qt.locale(), to.text, 'yyyy-MM-dd hh:mm')
                if(isNaN(a.getTime()) || isNaN(b.getTime()) || b <= a) {
                    GB.message('时间格式错误')
                    return
                }
                root.endTime = b.getTime()
                root.control.range = Math.max(10, Math.round((b - a) / 1000))
            }
        }
        AppButton { iconName: 'live'; text: '实时'; onClicked: { root.endTime = 0; root.refresh() } }
        AppButton { iconName: 'export'; text: '导出'; onClicked: exportDialog.open() }
    }

    FileDialog {
        id: exportDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: 'csv'
        nameFilters: ['CSV (*.csv)']
        onAccepted: {
            GB.engine.exportHistory(root.tags, root.shownEnd - root.span * 1000, root.shownEnd, file, function(ok) {
                GB.message(ok ? '导出完成' : '导出失败')
            })
        }
    }
}
