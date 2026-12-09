import QtQuick
import QtQuick.Controls as C

C.ComboBox {
    id: box
    property bool metric: false
    property int chosenIndex: 0
    implicitHeight: 38
    implicitWidth: 184
    currentIndex: chosenIndex
    hoverEnabled: true
    textRole: ""
    leftPadding: 12
    rightPadding: 29
    background: Rectangle {
        radius: 7
        color: "#23242e"
        border.color: box.activeFocus || box.popup.visible ? "#ac8ce4" : box.hovered ? "#555669" : "#373946"
    }
    contentItem: Text {
        text: box.displayText
        color: "#f1eff7"
        font.pixelSize: 13
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: Icon {
        symbol: "down"
        font.pixelSize: 12
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
    }
    delegate: C.ItemDelegate {
        id: row
        required property int index
        required property var modelData
        width: ListView.view.width
        height: 34
        hoverEnabled: true
        highlighted: box.highlightedIndex === index
        background: Rectangle {
            radius: 4
            color: row.highlighted ? "#393249" : row.hovered ? "#30313c" : "transparent"
        }
        contentItem: Item {
            Text {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: row.modelData
                color: row.index === box.currentIndex ? "#d1b6ff" : "#ebeaf3"
                font.pixelSize: 13
            }
            Text {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: box.metric ? (backend.stats.numbers[row.index] || "—") : ""
                font.pixelSize: 12
                color: "#b7b3c5"
            }
        }
    }
    popup: C.Popup {
        y: box.height + 4
        width: box.width
        padding: 5
        implicitHeight: Math.min(300, contentItem.implicitHeight + 10)
        margins: 8
        background: Rectangle {
            color: "#242530"
            border.color: "#424452"
            radius: 9
        }
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: box.popup.visible ? box.delegateModel : null
            currentIndex: box.highlightedIndex
            boundsBehavior: Flickable.StopAtBounds
            C.ScrollIndicator.vertical: C.ScrollIndicator {}
        }
    }
}
