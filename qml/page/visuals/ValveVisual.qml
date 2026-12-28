import QtQuick 2.14

CanvasVisual {
    function draw(c, w, h) {
        var cx = w / 2, cy = h * 0.62, r = Math.min(w / 2, h * 0.38) - 2
        polygon(c, [2, cy - r * 0.8, cx, cy, 2, cy + r * 0.8])
        polygon(c, [w - 2, cy - r * 0.8, cx, cy, w - 2, cy + r * 0.8])
        c.strokeStyle = '#94a3b8'; c.lineWidth = 3
        c.beginPath(); c.moveTo(cx, cy); c.lineTo(cx, h * 0.2); c.stroke()
        c.fillStyle = stateColor; c.strokeStyle = '#64748b'; c.lineWidth = 2
        c.beginPath(); c.roundedRect(cx - r * 0.55, 2, r * 1.1, h * 0.2, 3, 3); c.fill(); c.stroke()
    }
}
