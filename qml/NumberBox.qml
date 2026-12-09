import QtQuick
import QtQuick.Controls as C

Rectangle {
    id: control
    property string caption
    property int number
    property int low: 0
    property int high: 320
    signal commit(int result)
    implicitHeight: 35
    implicitWidth: 96
    color: "#23242e"
    border.color: field.activeFocus ? "#bb9af9" : "#383944"
    radius: 7
    Text {
        anchors.left: parent.left
        anchors.leftMargin: 11
        anchors.verticalCenter: parent.verticalCenter
        text: control.caption
        color: "#a5a5b7"
        font.pixelSize: 12
    }
    C.TextField {
        id: field
        anchors.fill: parent
        anchors.leftMargin: 28
        anchors.rightMargin: 24
        font.pixelSize: 13
        color: "#f0eff6"
        selectByMouse: true
        text: String(control.number)
        padding: 2
        horizontalAlignment: TextInput.AlignHCenter
        verticalAlignment: TextInput.AlignVCenter
        background: null
        validator: IntValidator {
            bottom: control.low
            top: control.high
        }
        function finish() {
            const val = Math.min(control.high, Math.max(control.low, parseInt(text) || control.low));
            if (val !== control.number)
                control.commit(val);
            text = Qt.binding(() => String(control.number));
        }
        onAccepted: finish()
        onActiveFocusChanged: if (!activeFocus)
            finish()
    }
    Column {
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        Repeater {
            model: 2
            C.AbstractButton {
                required property int index
                width: 24
                height: 16
                hoverEnabled: true
                autoRepeat: true
                contentItem: Icon {
                    symbol: index === 0 ? "up" : "down"
                    font.pixelSize: 9
                    color: parent.hovered ? "#ffffff" : "#a8a7b8"
                }
                onClicked: control.commit(Math.min(control.high, Math.max(control.low, control.number + (index === 0 ? 1 : -1))))
            }
        }
    }
}
