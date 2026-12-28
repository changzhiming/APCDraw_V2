import QtQuick 2.14

//流动管道和传送带: 值不为 0 时运动, 负值反向
CanvasVisual {
    id: root
    readonly property bool moving: !control.hasTag || (control.value !== undefined && control.value !== 0)
    readonly property int direction: control.hasTag && control.value < 0 ? -1 : 1
    //管道按长边方向流动
    readonly property bool vertical: control.type === '流动管道' && height > width

    NumberAnimation on angle {
        from: 0; to: 1; duration: 700; loops: Animation.Infinite
        running: control.runMode && control.visible && root.moving
    }
    onMovingChanged: requestPaint()
    function draw(c, w, h) {
        var color = control.bad ? '#d97706' : !moving ? control.offColor.toString()
            : control.ruleColor !== '' ? control.ruleColor : control.fillColor.toString()
        var phase = direction > 0 ? angle : 1 - angle
        if(control.type === '传送带') return belt(c, w, h, color, phase)
        var length = vertical ? h : w, thick = vertical ? w : h
        var size = Math.max(4, Math.min(thick, 24))
        if(vertical) { c.translate(w, 0); c.rotate(Math.PI / 2) }
        var y = (thick - size) / 2
        c.fillStyle = '#94a3b8'
        c.fillRect(0, y, length, size)
        c.fillStyle = color
        c.fillRect(0, y + 2, length, size - 4)
        c.fillStyle = 'rgba(255,255,255,0.8)'
        var step = size * 2.5
        for(var x = (phase - 1) * step; x < length; x += step) {
            var from = Math.max(0, x), to = Math.min(length, x + size)
            if(to > from) c.fillRect(from, y + size * 0.35, to - from, size * 0.3)
        }
    }
    function belt(c, w, h, color, phase) {
        var r = Math.max(4, Math.min(h * 0.25, w / 8)), y = h - r - 2
        c.lineWidth = 4
        c.strokeStyle = '#475569'
        c.beginPath(); c.moveTo(r + 2, y - r); c.lineTo(w - r - 2, y - r); c.moveTo(r + 2, y + r); c.lineTo(w - r - 2, y + r); c.stroke()
        c.lineWidth = 2
        for(var i = 0; i < 4; i++) {
            var x = r + 2 + (w - 2 * r - 4) * i / 3
            c.fillStyle = color
            circle(c, x, y, r - 1)
            var a = angle * Math.PI * 2 * direction
            c.beginPath(); c.moveTo(x, y); c.lineTo(x + (r - 1) * Math.cos(a), y + (r - 1) * Math.sin(a)); c.stroke()
        }
        //带上的物料
        var box = Math.min(h - 2 * r - 6, w / 6), step = w / 2
        if(box < 4) return
        c.fillStyle = '#d6a15f'
        for(var p = (phase - 1) * step; p < w; p += step) {
            var left = Math.max(2, p), right = Math.min(w - 2, p + box)
            if(right > left) c.fillRect(left, y - r - box - 2, right - left, box)
        }
    }
}
