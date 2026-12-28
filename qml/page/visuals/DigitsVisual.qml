import QtQuick 2.14

//七段数码管
CanvasVisual {
    showCaption: false
    function draw(c, w, h) {
        c.fillStyle = '#eef4f0'; c.strokeStyle = '#b8c1cc'
        polygon(c, [1, 1, w - 1, 1, w - 1, h - 1, 1, h - 1])
        var shown = control.runMode ? (control.value === undefined ? '---' : control.display.split(' ')[0]) : '123.4'
        //上 右上 右下 下 左下 左上 中
        var segments = {'0': 0x3f, '1': 0x06, '2': 0x5b, '3': 0x4f, '4': 0x66, '5': 0x6d,
                        '6': 0x7d, '7': 0x07, '8': 0x7f, '9': 0x6f, '-': 0x40}
        var count = shown.replace(/\./g, '').length
        var dw = Math.min((w - 8) / Math.max(1, count), h * 0.6)
        var dh = Math.min(h - 10, dw * 1.8)
        var x = (w - dw * count) / 2, y = (h - dh) / 2
        var t = Math.max(2, dw * 0.12), gw = dw * 0.7, half = dh / 2
        c.fillStyle = control.bad || control.ruleColor !== '' ? stateColor : control.fillColor.toString()
        for(var i = 0; i < shown.length; i++) {
            if(shown[i] === '.') {
                c.fillRect(x - dw * 0.2, y + dh - t, t, t)
                continue
            }
            var bits = segments[shown[i]] || 0
            var bars = [[x + t, y, gw - 2 * t, t], [x + gw - t, y + t, t, half - t], [x + gw - t, y + half, t, half - t],
                        [x + t, y + dh - t, gw - 2 * t, t], [x, y + half, t, half - t], [x, y + t, t, half - t],
                        [x + t, y + half - t / 2, gw - 2 * t, t]]
            for(var s = 0; s < 7; s++) if(bits & (1 << s)) c.fillRect(bars[s][0], bars[s][1], bars[s][2], bars[s][3])
            x += dw
        }
    }
}
