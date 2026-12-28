import QtQuick 2.14

//图元和工业组件的绘制基类: 实现 draw(c, w, h)
Canvas {
    id: canvas
    property var control
    property bool showCaption: true
    property real angle: 0
    readonly property int captionHeight: showCaption && control.text !== '' ? 20 : 0
    readonly property string stateColor: (control.bad ? '#d97706' : control.ruleColor !== '' ? control.ruleColor
        : control.isOn ? control.fillColor : control.offColor).toString()

    //任一项变化时重画
    readonly property var watched: [width, height, stateColor, angle, control.text, control.color, control.fillColor,
        control.offColor, control.minimum, control.maximum, control.sides, control.shownValue, control.display]
    onWatchedChanged: requestPaint()

    function draw(c, w, h) {}

    onPaint: {
        var c = getContext('2d')
        c.reset()
        c.lineWidth = 2
        c.strokeStyle = '#64748b'
        c.fillStyle = stateColor
        draw(c, width, height - captionHeight)
        if(captionHeight) label(c, control.text, width / 2, height - 5, 14)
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
