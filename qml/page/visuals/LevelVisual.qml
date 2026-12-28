import QtQuick 2.14

//液位计和温度计
CanvasVisual {
    function draw(c, w, h) {
        var cx = w / 2
        if(control.type === '液位计') {
            c.fillStyle = '#eef2f7'
            polygon(c, [2, 2, w - 2, 2, w - 2, h - 2, 2, h - 2])
            var level = (h - 8) * control.ratio
            c.fillStyle = stateColor
            c.fillRect(4, h - 4 - level, w - 8, level)
            c.strokeStyle = 'rgba(15,23,42,0.3)'; c.lineWidth = 1
            for(var i = 1; i < 10; i++) {
                var y = 4 + (h - 8) * i / 10
                c.beginPath(); c.moveTo(4, y); c.lineTo(i % 5 ? 10 : 16, y); c.stroke()
            }
            label(c, control.display, cx, h / 2 + 5, 14)
        } else {
            var bulb = Math.min(w / 3, h / 8), tube = bulb * 0.9
            var top = 20, bottom = h - bulb * 2
            c.fillStyle = '#eef2f7'
            polygon(c, [cx - tube / 2, top, cx + tube / 2, top, cx + tube / 2, bottom, cx - tube / 2, bottom])
            c.fillStyle = stateColor
            c.fillRect(cx - tube / 2 + 2, bottom - (bottom - top - 2) * control.ratio, tube - 4, (bottom - top - 2) * control.ratio + 2)
            circle(c, cx, h - bulb - 2, bulb)
            label(c, control.display, cx, 14, 12)
        }
    }
}
