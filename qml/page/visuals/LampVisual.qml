import QtQuick 2.14

CanvasVisual {
    function draw(c, w, h) {
        var cx = w / 2, cy = h / 2, r = radiusOf(w, h)
        bezel(c, cx, cy, r)
        c.fillStyle = stateColor
        circle(c, cx, cy, r * 0.76)
        var g = c.createRadialGradient(cx - r * 0.25, cy - r * 0.25, 0, cx, cy, r * 0.76)
        g.addColorStop(0, 'rgba(255,255,255,0.65)'); g.addColorStop(0.6, 'rgba(255,255,255,0.05)'); g.addColorStop(1, 'rgba(0,0,0,0.35)')
        c.fillStyle = g
        circle(c, cx, cy, r * 0.76)
    }
}
