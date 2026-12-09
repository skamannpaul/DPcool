import QtQuick
import QtQuick.Controls as C
import QtQuick.Layouts

ColumnLayout {
    id: panel
    required property bool diagnostics
    readonly property var s: backend.ui
    readonly property var live: backend.stats
    readonly property bool editable: !s.demo && !s.diagnostic && !s.serviceBusy
    readonly property bool ready: editable && s.online
    spacing: 12

    component Caption: Text {
        Layout.fillWidth: true
        color: "#b9b6cd"
        font.pixelSize: 12
        wrapMode: Text.Wrap
        lineHeight: 1.32
        textFormat: Text.PlainText
    }
    component SwitchLine: RowLayout {
        id: opt
        property string title
        property string hint
        property bool value
        signal toggle(bool next)
        Layout.fillWidth: true
        spacing: 18
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text {
                text: opt.title
                color: "#f2f0f9"
                font.pixelSize: 14
            }
            Caption {
                text: opt.hint
            }
        }
        Toggle {
            value: opt.value
            onClicked: opt.toggle(!value)
        }
    }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 78
        radius: 10
        color: "#262532"
        border.color: "#3d394c"
        RowLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 11
            Rectangle {
                width: 9
                height: 9
                radius: 5
                color: panel.s.online ? "#77e2bc" : panel.s.demo ? "#c6a7ff" : "#f0b576"
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Text {
                    text: panel.s.demo ? "模拟采集" : panel.s.diagnostic && !panel.s.installed ? "独立采集 · 只读检测" : panel.s.installed ? panel.s.online ? "Windows 服务运行中" : panel.s.serviceRunning ? "正在连接 Windows 服务" : "Windows 服务已停止" : panel.s.online ? "随界面运行" : "等待采集进程"
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                    color: "#f2effb"
                }
                Caption {
                    text: panel.live.available + " / " + panel.s.metrics.length + " 项可用    ·    " + panel.s.interval + " ms"
                }
            }
            Action {
                text: "重新检测"
                symbol: "sync"
                sz: 12
                enabled: panel.s.online && !panel.s.serviceBusy
                onClicked: backend.action("scan")
            }
        }
    }
    Caption {
        visible: text.length > 0
        color: panel.s.sensorInfo.length ? "#ebc495" : "#c6b1f8"
        text: panel.s.serviceBusy ? "正在处理服务请求，请留意 Windows 授权窗口…" : [panel.s.sensorInfo, panel.s.serviceNote].filter(t => t.length > 0).join("   ·   ")
    }
    Flickable {
        id: options
        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: !panel.diagnostics
        clip: true
        contentWidth: width
        contentHeight: controls.implicitHeight + 6
        boundsBehavior: Flickable.StopAtBounds
        C.ScrollBar.vertical: C.ScrollBar {}
        ColumnLayout {
            id: controls
            width: options.width - 9
            spacing: 13
            Caption {
                text: panel.s.installed ? "关闭界面后，服务会继续采集并刷新已推送的页面。点击主界面的「断开」可停止刷新。" : "安装后可在登录前运行，退出界面后仍会刷新水冷屏。首次安装需管理员授权，请在安装后推送一次布局。"
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Action {
                    text: panel.s.installed ? panel.s.serviceRunning ? "停止服务" : "启动服务" : "安装并启动服务"
                    primary: !panel.s.installed || !panel.s.serviceRunning
                    enabled: panel.editable
                    sz: 12
                    onClicked: backend.manageService(panel.s.installed ? panel.s.serviceRunning ? "stop" : "start" : "install")
                }
                Action {
                    visible: panel.s.installed
                    text: "更新服务"
                    enabled: panel.editable
                    sz: 12
                    onClicked: backend.manageService("install")
                }
                Item {
                    Layout.fillWidth: true
                }
                Action {
                    visible: panel.s.installed
                    text: "卸载服务"
                    danger: true
                    quiet: true
                    enabled: panel.editable
                    sz: 12
                    onClicked: confirmRemoval.open()
                }
            }
            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: "#383747"
            }
            SwitchLine {
                title: "开机启动后台服务"
                hint: "与登录时启动编辑器分开控制"
                value: panel.s.serviceAuto
                enabled: panel.editable && panel.s.installed
                onToggle: next => backend.manageService(next ? "auto" : "manual")
            }
            SwitchLine {
                title: "启动时恢复上次推送"
                hint: "手动断开后保持停止，重新推送可恢复"
                value: panel.s.resume
                enabled: panel.ready
                onToggle: next => backend.configure("resume", next)
            }
            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: "采集间隔"
                    color: "#edeaf7"
                    font.pixelSize: 14
                    Layout.fillWidth: true
                }
                Choice {
                    Layout.preferredWidth: 150
                    implicitHeight: 33
                    model: ["0.5 秒", "1 秒", "2 秒", "5 秒"]
                    chosenIndex: [500, 1000, 2000, 5000].indexOf(panel.s.interval)
                    enabled: panel.ready
                    onActivated: i => backend.configure("interval", [500, 1000, 2000, 5000][i])
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: "水泵转速通道"
                    color: "#edeaf7"
                    font.pixelSize: 14
                    Layout.fillWidth: true
                }
                Choice {
                    Layout.preferredWidth: 255
                    implicitHeight: 33
                    enabled: panel.ready && panel.s.hardwareEnabled
                    model: panel.s.pumpLabels
                    chosenIndex: panel.s.pumpIndex
                    onActivated: i => backend.configure("pump", i)
                }
            }
            SwitchLine {
                title: "独立硬件采集"
                hint: "读取 CPU、主板和硬盘。Windows 与显卡读数始终保留。"
                value: panel.s.hardwareEnabled
                enabled: panel.ready
                onToggle: next => backend.configure("hardwareEnabled", next)
            }
            SwitchLine {
                title: "DeepCool 备用数据源"
                hint: "默认关闭。开启后仅补充缺失的读数，不覆盖独立采集结果。"
                value: panel.s.fallback
                enabled: panel.ready
                onToggle: next => backend.configure("fallback", next)
            }
            Caption {
                text: "硬件读数只用于显示。服务不会调整风扇、水泵或主板设置，也不会安装内核驱动。"
            }
        }
    }
    ColumnLayout {
        visible: panel.diagnostics
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 5
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 16
            Caption {
                text: "监测项"
            }
            Caption {
                text: "当前读数"
                Layout.preferredWidth: 104
                Layout.fillWidth: false
                horizontalAlignment: Text.AlignRight
            }
            Caption {
                text: "数据来源"
                Layout.preferredWidth: 174
                Layout.fillWidth: false
                horizontalAlignment: Text.AlignRight
            }
        }
        ListView {
            id: metrics
            objectName: "metricSources"
            Layout.fillHeight: true
            Layout.fillWidth: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: panel.s.metrics.length
            C.ScrollBar.vertical: C.ScrollBar {}
            delegate: Rectangle {
                id: row
                required property int index
                width: metrics.width - 6
                height: 32
                radius: 4
                color: index % 2 === 0 ? "#252631" : "transparent"
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 10
                    Text {
                        text: panel.s.metrics[row.index] || ""
                        color: "#e4e2ef"
                        font.pixelSize: 13
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                    Text {
                        text: panel.live.numbers[row.index] || "—"
                        Layout.preferredWidth: 104
                        horizontalAlignment: Text.AlignRight
                        color: "#d4bbff"
                        font.weight: Font.DemiBold
                        font.pixelSize: 13
                    }
                    Text {
                        text: panel.live.origins[row.index] || "未读取"
                        textFormat: Text.PlainText
                        color: text === "未读取" ? "#e2ae83" : "#b7b9cb"
                        Layout.preferredWidth: 174
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideRight
                        font.pixelSize: 12
                    }
                }
            }
        }
        Caption {
            text: "无法读取时显示 —。合计功耗只包含 CPU 和 GPU。"
        }
    }
    C.Popup {
        id: confirmRemoval
        parent: C.Overlay.overlay
        anchors.centerIn: parent
        modal: true
        focus: true
        width: 360
        padding: 20
        background: Rectangle {
            radius: 12
            color: "#252431"
            border.color: "#514961"
        }
        contentItem: ColumnLayout {
            spacing: 16
            Text {
                text: "卸载 DPcool 后台服务？"
                color: "white"
                font.pixelSize: 16
            }
            Caption {
                text: "将停止后台刷新并保留布局。编辑器仍可随窗口采集数据。其他软件及驱动不受影响。"
            }
            RowLayout {
                Item {
                    Layout.fillWidth: true
                }
                Action {
                    text: "取消"
                    onClicked: confirmRemoval.close()
                }
                Action {
                    text: "卸载服务"
                    danger: true
                    onClicked: {
                        confirmRemoval.close();
                        backend.manageService("remove");
                    }
                }
            }
        }
    }
}
