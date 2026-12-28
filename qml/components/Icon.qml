import QtQuick 2.14
import QtQuick.Controls.impl 2.14
import "../shared"

//resources/icons 下的单色图标, 可着色
IconImage {
    property string symbol
    property int size: 18
    width: size
    height: size
    sourceSize.width: size
    sourceSize.height: size
    source: symbol ? 'qrc:/icons/' + symbol + '.svg' : ''
    color: Theme.icon
}
