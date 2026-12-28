import QtQuick 2.14

CanvasVisual {
    id: root
    function draw(c, w, h) {
        var sh = Math.min(h, w / 2), y = h / 2 - sh / 2
        c.fillStyle = stateColor
        c.beginPath(); c.roundedRect(1, y + 1, w - 2, sh - 2, 4, 4); c.fill(); c.stroke()
        var knob = w / 2 - 4, x = control.isOn ? w - knob - 4 : 4
        var g = c.createLinearGradient(0, y, 0, y + sh)
        g.addColorStop(0, '#ffffff'); g.addColorStop(1, '#cbd5e1')
        c.fillStyle = g
        c.beginPath(); c.roundedRect(x, y + 4, knob, sh - 8, 3, 3); c.fill(); c.stroke()
        c.fillStyle = '#334155'; c.font = 'bold ' + Math.round(sh * 0.3) + 'px sans-serif'; c.textAlign = 'center'
        c.fillText(control.isOn ? 'ON' : 'OFF', x + knob / 2, h / 2 + sh * 0.11)
    }
    MouseArea {
        anchors.fill: parent
        enabled: root.control.hasTag
        onClicked: root.control.write(root.control.value ? 0 : 1)
    }
}
