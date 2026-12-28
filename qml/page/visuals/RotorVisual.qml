import QtQuick 2.14

//电机, 水泵和风机, 运行时叶轮旋转
CanvasVisual {
    NumberAnimation on angle {
        from: 0; to: Math.PI * 2; duration: 1200; loops: Animation.Infinite
        running: control.runMode && control.visible && control.isOn
    }
    function draw(c, w, h) {
        var cx = w / 2, cy = h / 2, r = radiusOf(w, h)
        var pump = control.type === '水泵'
        if(pump) {
            c.fillStyle = '#cbd5e1'
            polygon(c, [cx - r * 0.9, h - 2, cx + r * 0.9, h - 2, cx, cy])
            polygon(c, [cx, cy - r * 0.8, cx + r, cy - r * 0.8, cx + r, cy - r * 0.35, cx, cy - r * 0.35])
        }
        bezel(c, cx, cy, r * 0.82)
        c.fillStyle = stateColor
        circle(c, cx, cy, r * 0.66)
        c.fillStyle = '#ffffff'
        var blades = control.type === '风机' ? 5 : 3
        for(var k = 0; k < blades; k++) {
            var a = angle + k * Math.PI * 2 / blades
            polygon(c, [cx, cy, cx + r * 0.55 * Math.cos(a), cy + r * 0.55 * Math.sin(a),
                        cx + r * 0.4 * Math.cos(a + 0.6), cy + r * 0.4 * Math.sin(a + 0.6)])
        }
        circle(c, cx, cy, r * 0.17)
        if(control.type === '电机') {
            c.fillStyle = '#334155'; c.font = 'bold ' + Math.round(r * 0.22) + 'px sans-serif'; c.textAlign = 'center'
            c.fillText('M', cx, cy + r * 0.08)
        }
    }
}
