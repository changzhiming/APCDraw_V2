import QtQuick 2.14

CanvasVisual {
    function draw(c, w, h) {
        var cx = w / 2, cy = h / 2, r = radiusOf(w, h)
        bezel(c, cx, cy, r)
        c.fillStyle = '#ffffff'
        circle(c, cx, cy, r * 0.9)
        var start = Math.PI * 0.75, sweep = Math.PI * 1.5, at = start + sweep * control.ratio
        c.strokeStyle = '#e2e8f0'; c.lineWidth = r * 0.1
        c.beginPath(); c.arc(cx, cy, r * 0.74, start, start + sweep); c.stroke()
        c.strokeStyle = stateColor
        c.beginPath(); c.arc(cx, cy, r * 0.74, start, at); c.stroke()
        c.strokeStyle = '#94a3b8'; c.lineWidth = 1.5
        for(var i = 0; i <= 10; i++) {
            var a = start + sweep * i / 10
            c.beginPath()
            c.moveTo(cx + r * 0.58 * Math.cos(a), cy + r * 0.58 * Math.sin(a))
            c.lineTo(cx + r * 0.66 * Math.cos(a), cy + r * 0.66 * Math.sin(a))
            c.stroke()
        }
        c.strokeStyle = '#dc2626'; c.lineWidth = 3
        c.beginPath(); c.moveTo(cx, cy); c.lineTo(cx + r * 0.62 * Math.cos(at), cy + r * 0.62 * Math.sin(at)); c.stroke()
        c.fillStyle = '#475569'; circle(c, cx, cy, Math.max(3, r * 0.07))
        label(c, String(control.minimum), cx - r * 0.45, cy + r * 0.68, 11)
        label(c, String(control.maximum), cx + r * 0.45, cy + r * 0.68, 11)
        label(c, control.display, cx, cy + r * 0.42, Math.max(12, Math.round(r * 0.18)))
    }
}
