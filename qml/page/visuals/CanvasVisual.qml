import QtQuick

//图元和工业组件的绘制基类: 实现 draw(c, w, h)
Canvas {
    id: canvas
    property var control
    property bool showCaption: true
    property real angle: 0
    readonly property int captionHeight: showCaption && control.caption !== '' ? 20 : 0
    readonly property string stateColor: (control.bad ? '#d97706' : control.ruleColor !== '' ? control.ruleColor
        : control.isOn ? control.fillColor : control.offColor).toString()

    //任一项变化时重画 (避免每帧构造 JS 数组; 不可见时跳过绘制)
    function schedulePaint() {
        if(visible && width > 0 && height > 0) requestPaint()
    }
    onWidthChanged: schedulePaint()
    onHeightChanged: schedulePaint()
    onVisibleChanged: schedulePaint()
    onStateColorChanged: schedulePaint()
    onAngleChanged: schedulePaint()
    Connections {
        target: canvas.control
        function onCaptionChanged() { canvas.schedulePaint() }
        function onColorChanged() { canvas.schedulePaint() }
        function onFillColorChanged() { canvas.schedulePaint() }
        function onOffColorChanged() { canvas.schedulePaint() }
        function onMinimumChanged() { canvas.schedulePaint() }
        function onMaximumChanged() { canvas.schedulePaint() }
        function onSidesChanged() { canvas.schedulePaint() }
        function onShownValueChanged() { canvas.schedulePaint() }
        function onDisplayChanged() { canvas.schedulePaint() }
    }

    function draw(c, w, h) {}

    onPaint: {
        var c = getContext('2d')
        c.reset()
        c.lineWidth = 2
        c.strokeStyle = '#64748b'
        c.fillStyle = stateColor
        draw(c, width, height - captionHeight)
        if(captionHeight) label(c, control.caption, width / 2, height - 5, 14)
    }

    function radiusOf(w, h) { return Math.max(1, Math.min(w, h) / 2 - 2) }
    function label(c, text, x, y, size) {
        c.fillStyle = control.color.toString()
        c.font = size + 'px sans-serif'
        c.textAlign = 'center'
        c.fillText(text, x, y)
    }
    function circle(c, x, y, r) {
        c.beginPath(); c.arc(x, y, r, 0, Math.PI * 2); c.closePath(); c.fill(); c.stroke()
    }
    function polygon(c, points) {
        c.beginPath(); c.moveTo(points[0], points[1])
        for(var i = 2; i < points.length; i += 2) c.lineTo(points[i], points[i + 1])
        c.closePath(); c.fill(); c.stroke()
    }
    //金属外圈
    function bezel(c, x, y, r) {
        var g = c.createLinearGradient(x - r, y - r, x + r, y + r)
        g.addColorStop(0, '#f8fafc'); g.addColorStop(0.5, '#cbd5e1'); g.addColorStop(1, '#94a3b8')
        c.save(); c.fillStyle = g; circle(c, x, y, r); c.restore()
    }
}
