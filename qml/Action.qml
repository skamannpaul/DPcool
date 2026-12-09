import QtQuick
import QtQuick.Controls as C

C.AbstractButton {
    id: button
    property string symbol: ""
    property bool quiet: false
    property bool chosen: false
    property bool primary: false
    property bool danger: false
    property string tip: ""
    property int sz: 13
    property color tone: danger ? "#ff959c" : primary ? "#181025" : chosen ? "#d1baff" : "#e0e1ea"
    implicitWidth: Math.max(32, line.implicitWidth + (text ? 24 : 16))
    implicitHeight: 34
    hoverEnabled: true
    opacity: enabled ? 1 : 0.43
    Accessible.name: text || tip
    background: Rectangle {
        radius: 7
        color: button.primary ? (button.down ? "#a98cef" : button.hovered ? "#d3bdff" : "#c0a0ff") : button.chosen ? "#39304e" : button.down ? "#393946" : button.hovered ? "#30313d" : button.quiet ? "transparent" : "#23242e"
        border.width: button.visualFocus || (!button.quiet && !button.primary) ? 1 : 0
        border.color: button.visualFocus ? "#c2a5ff" : button.chosen ? "#70588f" : "#373843"
    }
    contentItem: Item {
        Row {
            id: line
            anchors.centerIn: parent
            spacing: 8
            Icon {
                visible: !!button.symbol
                symbol: button.symbol
                color: button.tone
                font.pixelSize: button.sz + 2
                anchors.verticalCenter: parent.verticalCenter
            }
            Text {
                visible: !!button.text
                text: button.text
                color: button.tone
                font.pixelSize: button.sz
                font.weight: button.primary ? Font.DemiBold : Font.Medium
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
    C.ToolTip.visible: tip.length > 0 && hovered && !down
    C.ToolTip.text: tip
    C.ToolTip.delay: 450
}
