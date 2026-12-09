import QtQuick
import QtQuick.Controls as C

C.AbstractButton {
    id: control
    property bool value: false
    hoverEnabled: true
    implicitWidth: pair.implicitWidth
    implicitHeight: 30
    opacity: enabled ? 1 : 0.5
    contentItem: Row {
        id: pair
        spacing: 10
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 34
            height: 20
            radius: 10
            color: control.value ? "#bd9bf7" : control.hovered ? "#595968" : "#41424f"
            border.color: control.visualFocus ? "white" : "transparent"
            Rectangle {
                width: 14
                height: 14
                radius: 7
                y: 3
                x: control.value ? 17 : 3
                color: control.value ? "#241736" : "#eeeeff"
                Behavior on x {
                    NumberAnimation {
                        duration: 95
                    }
                }
            }
        }
        Text {
            visible: !!control.text
            text: control.text
            color: "#d3d4df"
            font.pixelSize: 13
            anchors.verticalCenter: parent.verticalCenter
        }
    }
}
