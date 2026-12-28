import QtQuick 2.14

//液位计, 储罐和温度计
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
        } else if(control.type === '储罐') {
            var cap = Math.min(h * 0.12, w * 0.2), top0 = cap + 2, bottom0 = h - cap - 8
            function ellipse(y) { c.beginPath(); c.ellipse(4, y - cap, w - 8, cap * 2); c.fill(); c.stroke() }
            c.fillStyle = '#64748b'
            c.fillRect(w * 0.15, bottom0, 6, h - bottom0 - 1)
            c.fillRect(w * 0.85 - 6, bottom0, 6, h - bottom0 - 1)
            c.fillStyle = '#e2e8f0'
            ellipse(bottom0)
            c.fillRect(4, top0, w - 8, bottom0 - top0)
            var y0 = bottom0 - (bottom0 - top0) * control.ratio
            if(control.ratio > 0) {
                c.fillStyle = stateColor
                c.strokeStyle = stateColor
                ellipse(bottom0)
                c.fillRect(4, y0, w - 8, bottom0 - y0)
                ellipse(y0)
            }
            c.strokeStyle = '#64748b'
            c.beginPath(); c.moveTo(4, top0); c.lineTo(4, bottom0); c.moveTo(w - 4, top0); c.lineTo(w - 4, bottom0); c.stroke()
            c.fillStyle = 'rgba(226,232,240,0.6)'
            ellipse(top0)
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
