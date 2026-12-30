import QtQuick 2.14

//编辑时的点阵网格, 点的位置就是吸附位置.
//按当前缩放重新生成点阵并抵消父控件的缩放, 点才能始终清晰
Item {
    id: grid
    property real zoom: 1
    //一块含 100x100 的画面, floor 保证抵消后不小于原像素, 不会丢点
    readonly property int tile: Math.floor(100 * zoom + 0.001)

    function dots() {
        var step = zoom >= 0.7 ? 10 : zoom >= 0.35 ? 20 : 50       //缩小时抽稀
        var size = zoom < 1.5 ? 1 : zoom < 3 ? 2 : 3
        var rects = ''
        for(var x = 0; x < 100; x += step) {
            for(var y = 0; y < 100; y += step) {
                rects += '<rect x="' + Math.round(x * tile / 100) + '" y="' + Math.round(y * tile / 100)
                        + '" width="' + size + '" height="' + size + '"/>'
            }
        }
        return 'data:image/svg+xml,' + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="' + tile
                + '" height="' + tile + '"><g fill="#5f6e80">' + rects + '</g></svg>')
    }

    Image {
        width: grid.width * grid.tile / 100
        height: grid.height * grid.tile / 100
        scale: 100 / grid.tile
        transformOrigin: Item.TopLeft
        smooth: false
        source: grid.visible ? grid.dots() : ''
        fillMode: Image.Tile
        horizontalAlignment: Image.AlignLeft
        verticalAlignment: Image.AlignTop
    }
}
