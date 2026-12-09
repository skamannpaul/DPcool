import QtQuick
import QtQuick.Controls as C
import QtQuick.Layouts

Rectangle {
    id: pane
    color: "#191a21"
    readonly property var s: backend.ui
    readonly property var live: backend.stats
    readonly property bool compact: height < 590
    readonly property int activeTheme: s.active
    onActiveThemeChanged: if (scroll) scroll.contentY = 0
    function editSelected() {
        scroll.contentY = 0;
        metricChoice.forceActiveFocus();
        metricChoice.popup.open();
    }
    Rectangle {
        height: parent.height
        width: 1
        color: "#30313a"
    }
    component Label: Text {
        font.pixelSize: 12
        color: "#aaaabd"
    }
    component Rule: Rectangle {
        height: 1
        Layout.fillWidth: true
        color: "#31313c"
        Layout.topMargin: pane.compact ? 2 : 6
        Layout.bottomMargin: pane.compact ? 2 : 4
    }
    Flickable {
        id: scroll
        anchors.fill: parent
        anchors.margins: 1
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: width
        contentHeight: column.implicitHeight + 35
        C.ScrollBar.vertical: C.ScrollBar {}
        ColumnLayout {
            id: column
            x: 17
            y: pane.compact ? 10 : 18
            width: scroll.width - 34
            spacing: pane.compact ? 5 : 10
            ColumnLayout {
                id: gaming
                visible: pane.s.game || pane.s.needsFrames || pane.s.needsUpdate
                Layout.fillWidth: true
                spacing: 7
                RowLayout {
                    visible: pane.s.game
                    Layout.fillWidth: true
                    Text {
                        text: "游戏布局"
                        color: "#f7f6ff"
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        Layout.fillWidth: true
                    }
                    Label { text: "夜间模式" }
                    Toggle {
                        objectName: "gameNight"
                        value: pane.s.night
                        enabled: !pane.s.inspecting
                        onClicked: backend.change("night", !value)
                    }
                }
                RowLayout {
                    visible: pane.s.game && !pane.s.inspecting
                    Layout.fillWidth: true
                    Label { text: "显存预警"; Layout.fillWidth: true }
                    NumberBox {
                        objectName: "vramAlert"
                        Layout.preferredWidth: 114
                        caption: "%"
                        low: 50
                        high: 100
                        number: pane.s.vramAlert
                        onCommit: r => backend.change("vramAlert", r)
                    }
                }
                RowLayout {
                    visible: pane.s.game && pane.s.corner >= 0 && !pane.s.inspecting
                    Layout.fillWidth: true
                    Label { text: "右下角" }
                    Choice {
                        objectName: "gameCorner"
                        Layout.fillWidth: true
                        Layout.preferredWidth: 135
                        implicitHeight: 32
                        model: pane.s.metrics
                        chosenIndex: pane.s.cornerMetric
                        enabled: pane.s.corner >= 0 && !pane.s.locks[pane.s.corner]
                        onActivated: i => {
                            backend.select(pane.s.corner)
                            backend.change("metric", i)
                        }
                    }
                }
                RowLayout {
                    visible: pane.s.hasGameClock && !pane.s.inspecting
                    Layout.fillWidth: true
                    Toggle {
                        objectName: "clockDate"
                        text: pane.width < 260 ? "日期" : "顶栏日期"
                        value: pane.s.clockDate
                        onClicked: backend.change("clockDate", !value)
                    }
                    Item { Layout.fillWidth: true }
                    Choice {
                        objectName: "clockFormat"
                        Accessible.name: "日期格式"
                        Layout.preferredWidth: 114
                        implicitHeight: 32
                        model: ["月-日", "年-月-日"]
                        chosenIndex: pane.s.clockYear ? 1 : 0
                        enabled: pane.s.clockDate
                        opacity: enabled ? 1 : 0.5
                        onActivated: i => backend.change("clockYear", i === 1)
                    }
                }
                RowLayout {
                    visible: pane.s.hasGameClock && !pane.s.inspecting
                    Layout.fillWidth: true
                    Toggle {
                        objectName: "clockWeekday"
                        text: pane.width < 260 ? "星期" : "显示星期"
                        value: pane.s.clockWeekday
                        onClicked: backend.change("clockWeekday", !value)
                    }
                    Item { Layout.fillWidth: true }
                    Toggle {
                        objectName: "clockSeconds"
                        text: pane.width < 260 ? "秒数" : "显示秒数"
                        value: pane.s.clockSeconds
                        onClicked: backend.change("clockSeconds", !value)
                    }
                }
                Text {
                    visible: pane.s.clockUpdate && !pane.s.inspecting
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: "请在设置 → 后台服务中更新服务，再推送新的顶栏时间格式。"
                    color: "#f4c37d"
                    font.pixelSize: 12
                }
                Text {
                    visible: pane.s.needsFrames || pane.s.needsUpdate
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    text: pane.s.needsUpdate ? "请在设置 → 后台服务中更新服务，以使用游戏布局。" : pane.s.frameStatus
                    color: pane.s.needsUpdate ? "#f4c37d" : "#c7b4eb"
                    font.pixelSize: 12
                }
                Rule {}
            }
            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: pane.s.inspecting ? "推送记录" : "组件属性"
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    color: "#f7f6ff"
                }
                Item {
                    Layout.fillWidth: true
                }
                Text {
                    visible: pane.s.index >= 0
                    text: pane.s.clockSelected ? backend.clockReading : pane.live.numbers[pane.s.metric] || "—"
                    font.family: "Segoe UI"
                    font.weight: Font.DemiBold
                    font.pixelSize: 15
                    color: "#c7a5ff"
                }
            }
            Text {
                visible: pane.s.index < 0
                text: pane.s.inspecting ? "正在预览上次成功发送的布局。返回编辑预览可继续修改草稿。" : pane.s.labels.length ? "在画布或左侧列表中选择一个组件，即可修改显示内容、位置和大小。" : "当前画布为空。添加组件开始设计，或按 Ctrl + Z 撤销删除。"
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                font.pixelSize: 13
                lineHeight: 1.5
                color: "#b2b3c3"
            }
            RowLayout {
                Layout.fillWidth: true
                visible: pane.s.index >= 0 && pane.s.itemHidden
                Label {
                    text: "已隐藏，不会推送"
                    Layout.fillWidth: true
                }
                Action {
                    symbol: "eye"
                    text: "显示"
                    sz: 12
                    onClicked: backend.action("visibility")
                }
            }
            RowLayout {
                Layout.fillWidth: true
                visible: pane.s.index >= 0 && pane.s.itemLocked
                Label {
                    text: (pane.s.labels[pane.s.index] || "") + " 已锁定"
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Action {
                    symbol: "unlock"
                    text: "解锁"
                    sz: 12
                    onClicked: backend.action("lock")
                }
            }
            ColumnLayout {
                visible: pane.s.index >= 0 && !pane.s.itemLocked
                Layout.fillWidth: true
                spacing: pane.compact ? 5 : 9
                Label {
                    text: "显示参数"
                    Layout.topMargin: pane.compact ? 0 : 5
                }
                Choice {
                    id: metricChoice
                    objectName: "metric"
                    Layout.fillWidth: true
                    metric: true
                    model: pane.s.metrics
                    chosenIndex: pane.s.metric
                    onActivated: function (i) {
                        backend.change("metric", i);
                    }
                }
                Text {
                    visible: pane.live.numbers[pane.s.metric] === "—"
                    text: pane.s.keys[pane.s.index] === "game.low" ? "需累计至少 100 个有效帧间隔" : pane.s.keys[pane.s.index]?.startsWith("game.") ? "等待有效的游戏帧数据" : "未读取到此传感器"
                    color: "#e1b68a"
                    font.pixelSize: 12
                }
                Label {
                    text: "组件样式"
                    Layout.topMargin: pane.compact ? 0 : 3
                }
                Choice {
                    Layout.fillWidth: true
                    model: pane.s.styleNames
                    chosenIndex: pane.s.style
                    onActivated: function (i) {
                        backend.change("style", i);
                    }
                }
                ColumnLayout {
                    visible: pane.s.power
                    Layout.fillWidth: true
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: "按功耗变色"
                            Layout.fillWidth: true
                        }
                        Toggle {
                            value: pane.s.tint
                            onClicked: backend.change("tint", !value)
                        }
                    }
                    Text {
                        visible: pane.s.tint
                        text: "低于首档为绿色，达到下列瓦数时变色"
                        font.pixelSize: 11
                        color: "#a8a5ba"
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                    }
                    Repeater {
                        model: pane.s.tint && pane.s.power ? 3 : 0
                        RowLayout {
                            id: limitRow
                            required property int index
                            Layout.fillWidth: true
                            Rectangle {
                                width: 8
                                height: 8
                                radius: 4
                                color: ["#6da8ff", "#ffad4a", "#ff6472"][limitRow.index]
                            }
                            Label {
                                text: ["蓝色", "橙色", "红色"][limitRow.index]
                                Layout.fillWidth: true
                            }
                            NumberBox {
                                Layout.preferredWidth: 114
                                caption: "W"
                                low: [1, pane.s.mid + 1, pane.s.high + 1][limitRow.index]
                                high: [pane.s.high - 1, pane.s.peak - 1, 9999][limitRow.index]
                                number: [pane.s.mid, pane.s.high, pane.s.peak][limitRow.index]
                                onCommit: r => backend.change(["mid", "high", "peak"][limitRow.index], r)
                            }
                        }
                    }
                    Text {
                        visible: pane.s.keys[pane.s.index] === "pair.power"
                        text: "仅合计 CPU 和 GPU，未包含其他部件。"
                        font.pixelSize: 11
                        color: "#b0adbd"
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                    }
                }
                Label {
                    text: "自定义名称"
                    Layout.topMargin: pane.compact ? 0 : 3
                }
                C.TextField {
                    id: nameField
                    Layout.fillWidth: true
                    implicitHeight: 36
                    color: "#efedf8"
                    font.pixelSize: 13
                    placeholderText: pane.s.metrics[pane.s.metric] || ""
                    placeholderTextColor: "#a8a8b9"
                    leftPadding: 11
                    maximumLength: 20
                    text: pane.s.label
                    background: Rectangle {
                        color: "#23242e"
                        border.color: parent.activeFocus ? "#c0a0ff" : "#383946"
                        radius: 7
                    }
                    onTextEdited: backend.setLabel(text)
                }
                Label {
                    text: pane.s.power && pane.s.tint ? "强调色 · 当前由功耗控制" : "强调色"
                    Layout.topMargin: pane.compact ? 0 : 3
                }
                RowLayout {
                    Layout.fillWidth: true
                    enabled: !(pane.s.power && pane.s.tint)
                    opacity: enabled ? 1 : 0.45
                    Repeater {
                        model: ["", "#be91ff", "#8986ff", "#5fdbcc", "#ffbf61", "#ff7778", "#e7edf7"]
                        C.AbstractButton {
                            id: chip
                            required property string modelData
                            required property int index
                            implicitWidth: 24
                            implicitHeight: 24
                            Accessible.name: modelData || "主题默认色"
                            background: Rectangle {
                                radius: width / 2
                                color: "transparent"
                                border.width: 1.5
                                border.color: chip.modelData === pane.s.accent ? "#ebdbff" : "transparent"
                                Rectangle {
                                    anchors.fill: parent
                                    anchors.margins: 4
                                    radius: width / 2
                                    color: chip.modelData || "#444451"
                                    Text {
                                        anchors.centerIn: parent
                                        text: chip.modelData ? "" : "A"
                                        font.pixelSize: 10
                                        color: "white"
                                    }
                                }
                            }
                            onClicked: backend.change("accent", modelData)
                        }
                    }
                }
                Rule {}
                RowLayout {
                    Text {
                        text: "位置与尺寸"
                        font.pixelSize: 14
                        font.weight: Font.Medium
                        color: "#efecf7"
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    Label {
                        text: "px"
                    }
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 8
                    rowSpacing: 8
                    NumberBox {
                        caption: "X"
                        Layout.fillWidth: true
                        number: pane.s.x
                        high: pane.s.width - pane.s.w
                        onCommit: r => backend.change("x", r)
                    }
                    NumberBox {
                        caption: "Y"
                        Layout.fillWidth: true
                        number: pane.s.y
                        high: pane.s.height - pane.s.h
                        onCommit: r => backend.change("y", r)
                    }
                    NumberBox {
                        caption: "宽"
                        Layout.fillWidth: true
                        number: pane.s.w
                        low: 36
                        high: pane.s.width - pane.s.x
                        onCommit: r => backend.change("w", r)
                    }
                    NumberBox {
                        caption: "高"
                        Layout.fillWidth: true
                        number: pane.s.h
                        low: 18
                        high: pane.s.height - pane.s.y
                        onCommit: r => backend.change("h", r)
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 7
                    Action {
                        symbol: "arrowUp"
                        tip: "上移一层"
                        Layout.fillWidth: true
                        enabled: pane.s.index < pane.s.labels.length - 1
                        onClicked: backend.action("up")
                    }
                    Action {
                        symbol: "arrowDown"
                        tip: "下移一层"
                        Layout.fillWidth: true
                        enabled: pane.s.index > 0
                        onClicked: backend.action("down")
                    }
                    Action {
                        symbol: "copy"
                        tip: "复制组件  Ctrl + D"
                        Layout.fillWidth: true
                        onClicked: backend.action("duplicate")
                    }
                    Action {
                        symbol: "trash"
                        danger: true
                        tip: "删除组件"
                        Layout.fillWidth: true
                        onClicked: backend.action("remove")
                    }
                }
            }
            Rule {}
            RowLayout {
                Text {
                    text: "屏幕方向"
                    font.pixelSize: 14
                    color: "#e7e6f1"
                }
                Item {
                    Layout.fillWidth: true
                }
                Choice {
                    Layout.preferredWidth: 114
                    implicitHeight: 34
                    enabled: !pane.s.inspecting
                    model: ["横向 0°", "纵向 90°", "横向 180°", "纵向 270°"]
                    chosenIndex: pane.s.angle / 90
                    onActivated: function (i) {
                        backend.change("angle", 90 * i);
                    }
                }
            }
        }
    }
}
