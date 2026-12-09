import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as C
import DPcool

Rectangle {
    id: workspace
    color: "#111217"
    readonly property var s: backend.ui
    property bool pixelView: false
    readonly property real zoom: pixelView ? 1 : Math.max(.35, Math.min((stage.width - 78) / s.width, (stage.height - 72) / s.height, 2.6))
    Rectangle {
        id: bar
        anchors.top: parent.top
        width: parent.width
        height: 58
        color: "#191a21"
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: "#2d2e37"
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            spacing: 5
            Rectangle {
                color: "#111218"
                radius: 8
                implicitHeight: 36
                implicitWidth: pair.implicitWidth + 6
                Row {
                    id: pair
                    spacing: 2
                    anchors.centerIn: parent
                    Action {
                        text: "编辑预览"
                        quiet: true
                        chosen: !workspace.s.inspecting
                        implicitHeight: 30
                        sz: 12
                        onClicked: backend.action("draft")
                    }
                    Action {
                        text: "上次推送"
                        quiet: true
                        chosen: workspace.s.inspecting
                        implicitHeight: 30
                        sz: 12
                        enabled: workspace.s.hasApplied
                        onClicked: backend.action("inspect")
                    }
                }
            }
            Item {
                Layout.fillWidth: true
            }
            Action {
                symbol: "undo"
                quiet: true
                tip: "撤销  Ctrl + Z"
                enabled: !workspace.s.inspecting && workspace.s.canUndo
                onClicked: backend.action("undo")
            }
            Action {
                symbol: "redo"
                quiet: true
                tip: "重做  Ctrl + Y"
                enabled: !workspace.s.inspecting && workspace.s.canRedo
                onClicked: backend.action("redo")
            }
            Rectangle {
                height: 18
                width: 1
                color: "#3e3e49"
                Layout.leftMargin: 4
                Layout.rightMargin: 4
            }
            Action {
                text: "1:1"
                quiet: true
                chosen: workspace.pixelView
                tip: "按屏幕像素预览"
                visible: workspace.width >= 436
                onClicked: {
                    workspace.pixelView = !workspace.pixelView;
                    backend.select(-1);
                }
            }
            Action {
                symbol: "grid"
                quiet: true
                tip: "吸附至 4 像素网格"
                chosen: workspace.s.snap
                enabled: !workspace.s.inspecting
                onClicked: backend.configure("snap", !workspace.s.snap)
            }
            Action {
                symbol: "reset"
                quiet: true
                tip: "恢复当前主题的初始布局，可撤销"
                enabled: !workspace.s.inspecting
                onClicked: backend.action("reset")
            }
        }
    }
    Item {
        id: stage
        anchors.top: bar.bottom
        anchors.bottom: bottom.top
        anchors.left: parent.left
        anchors.right: parent.right
        clip: true
        Canvas {
            anchors.fill: parent
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                const c = getContext("2d");
                c.clearRect(0, 0, width, height);
                c.fillStyle = "#2d2e3a";
                for (let x = 10; x < width; x += 18)
                    for (let y = 10; y < height; y += 18)
                        c.fillRect(x, y, 1.25, 1.25);
            }
        }
        MouseArea {
            anchors.fill: parent
            onClicked: backend.select(-1)
        }
        Rectangle {
            id: frame
            anchors.centerIn: parent
            width: lcd.width + 30
            height: lcd.height + 30
            radius: 19
            color: "#22232b"
            border.color: "#464753"
            Rectangle {
                anchors.fill: parent
                anchors.margins: 5
                color: "#0b0b0e"
                border.color: "#07070a"
                radius: 15
            }
            Lcd {
                id: lcd
                objectName: "screen"
                studio: backend
                anchors.centerIn: parent
                width: Math.round(workspace.s.width * workspace.zoom)
                height: Math.round(workspace.s.height * workspace.zoom)
            }
        }
    }
    Rectangle {
        id: bottom
        anchors.bottom: parent.bottom
        width: parent.width
        height: 42
        color: "#16171e"
        Rectangle {
            width: parent.width
            height: 1
            color: "#2a2b34"
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            spacing: 8
            Text {
                text: workspace.s.width + " × " + workspace.s.height
                font.pixelSize: 12
                color: "#bcbccc"
            }
            Text {
                text: "·  " + Math.round(workspace.zoom * 100) + "%"
                font.pixelSize: 12
                color: "#9a9aac"
            }
            Item {
                Layout.fillWidth: true
            }
            Text {
                text: workspace.s.inspecting ? "上次推送的布局 · 只读" : workspace.s.itemLocked ? "已锁定 · 解锁后可编辑" : workspace.s.itemHidden ? "已隐藏 · 可在左侧重新显示" : workspace.s.index < 0 ? "选择组件以编辑" : workspace.width > 490 ? "拖动组件移动  ·  拖动边框缩放  ·  方向键微调" : "拖动移动或缩放"
                color: "#a6a6b8"
                font.pixelSize: 12
            }
        }
    }
}
