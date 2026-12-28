import QtQuick 2.14

CanvasVisual {
    function draw(c, w, h) {
        var cx = w / 2, cy = h / 2, r = radiusOf(w, h)
        if(control.type === '矩形') {
            polygon(c, [1, 1, w - 1, 1, w - 1, h - 1, 1, h - 1])
        } else if(control.type === '圆形') {
            circle(c, cx, cy, r)
        } else if(control.type === '多边形') {
            var points = [], n = Math.max(3, control.sides)
            for(var i = 0; i < n; i++) {
                var a = Math.PI * 2 * i / n - Math.PI / 2
                points.push(cx + r * Math.cos(a), cy + r * Math.sin(a))
            }
            polygon(c, points)
        } else {
            //管线
            c.strokeStyle = stateColor; c.lineWidth = 6
            c.beginPath(); c.moveTo(0, cy); c.lineTo(w, cy); c.stroke()
            c.strokeStyle = 'rgba(255,255,255,0.5)'; c.lineWidth = 2
            c.beginPath(); c.moveTo(0, cy - 1.5); c.lineTo(w, cy - 1.5); c.stroke()
        }
    }
}
