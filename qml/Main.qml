import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as C
import DPcool

C.ApplicationWindow {
    id: root
    title: "DPcool  ·  水冷屏控制" + (s.demo ? "  /  演示" : "")
    readonly property var s: backend.ui
    width: Math.max(minimumWidth, Math.min(1240, Screen.desktopAvailableWidth - 48))
    height: Math.max(minimumHeight, Math.min(812, Screen.desktopAvailableHeight - 68))
    minimumWidth: 940
    minimumHeight: 614
    visible: false
    color: "#111217"
    palette.window: "#1b1c23"
    palette.windowText: "#ededf5"
    palette.highlight: "#a98bdc"
    palette.text: "#f4f3fa"
    palette.button: "#282933"
    function hideGallery() {
        themeLibrary.closeLibrary();
    }
    function showGallery() {
        themeLibrary.openLibrary();
    }
    function showSettings() {
        settings.tab = 0;
        settings.open();
    }
    onClosing: function (e) {
        if (s.tray && s.trayAvailable) {
            e.accepted = false;
            root.hide();
        }
    }
    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: !settings.visible && !themeLibrary.dialogOpen && s.canUndo && !s.inspecting
        onActivated: backend.action("undo")
    }
    Shortcut {
        sequences: [StandardKey.Redo]
        enabled: !settings.visible && !themeLibrary.dialogOpen && s.canRedo && !s.inspecting
        onActivated: backend.action("redo")
    }
    Shortcut {
        sequence: "Ctrl+D"
        enabled: !settings.visible && !themeLibrary.dialogOpen && s.index >= 0
        onActivated: backend.action("duplicate")
    }
    Shortcut {
        sequence: "Ctrl+Return"
        enabled: !settings.visible && !themeLibrary.dialogOpen && apply.enabled
        onActivated: backend.push()
    }
    header: Rectangle {
        height: 66
        color: "#1a1b22"
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: "#30313a"
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 21
            anchors.rightMargin: 20
            spacing: 12
            Lcd {
                studio: backend
                preview: -2
                Layout.preferredHeight: 34
                Layout.preferredWidth: 34
            }
            Text {
                text: "DPcool"
                font.family: "Segoe UI"
                font.pixelSize: 23
                font.weight: Font.DemiBold
                color: "#fbfaff"
                font.letterSpacing: -0.65
            }
            Rectangle {
                Layout.leftMargin: 8
                Layout.rightMargin: 8
                height: 24
                width: 1
                color: "#393944"
            }
            Icon {
                symbol: "display"
                font.pixelSize: 17
            }
            Text {
                text: "LM-Series"
                font.family: "Segoe UI"
                font.pixelSize: 15
                font.weight: Font.DemiBold
                color: "#eeeeF6"
            }
            Rectangle {
                implicitWidth: stateLine.implicitWidth + 18
                implicitHeight: 26
                radius: 13
                property color dot: s.demo ? "#bdadf8" : s.busy ? "#e7bb76" : s.linked ? "#70dbb1" : s.present ? "#b6b9ed" : "#b2b2c0"
                color: Qt.rgba(dot.r, dot.g, dot.b, 0.095)
                Row {
                    id: stateLine
                    spacing: 7
                    anchors.centerIn: parent
                    Rectangle {
                        height: 6
                        width: 6
                        radius: 3
                        color: stateLine.parent.dot
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        text: s.status
                        color: stateLine.parent.dot
                        font.pixelSize: 12
                    }
                }
            }
            Action {
                text: s.linked ? "断开" : "连接"
                implicitHeight: 29
                enabled: !s.diagnostic && !s.busy && s.present && !s.sending
                onClicked: backend.action(s.linked ? "disconnect" : "connect")
            }
            Item {
                Layout.fillWidth: true
            }
            Icon {
                symbol: "chart"
                color: s.demo ? "#cfb3ff" : "#80d5b0"
                font.pixelSize: 15
            }
            Text {
                text: s.installed && s.online ? "后台服务  ·  " + backend.stats.available + " 项" : backend.stats.source
                color: "#c4c3d0"
                font.pixelSize: 12
            }
            Rectangle {
                height: 22
                width: 1
                color: "#3a3a46"
                Layout.leftMargin: 6
            }
            Action {
                symbol: "gear"
                text: "设置"
                quiet: true
                onClicked: root.showSettings()
            }
        }
    }
    RowLayout {
        spacing: 0
        anchors.fill: parent
        Library {
            id: themeLibrary
            onEditRequested: inspector.editSelected()
            Layout.preferredWidth: root.width < 1090 ? 196 : 230
            Layout.fillHeight: true
        }
        Workspace {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 340
        }
        Inspector {
            id: inspector
            Layout.preferredWidth: root.width < 1090 ? 235 : 270
            Layout.fillHeight: true
        }
    }
    footer: Rectangle {
        height: 68
        color: "#1a1b22"
        Rectangle {
            width: parent.width
            height: 1
            color: "#30313a"
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 21
            anchors.rightMargin: 20
            spacing: 14
            Toggle {
                text: "登录启动编辑器"
                value: s.autoStart
                enabled: !s.demo && !s.diagnostic
                onClicked: backend.configure("autoStart", !value)
            }
            Rectangle {
                height: 18
                width: 1
                color: "#3c3b47"
            }
            Text {
                visible: root.width > 1070
                text: s.cycle ? "多页轮播 · " + s.period + " 秒" : "单页显示"
                font.pixelSize: 12
                color: "#b1b1c0"
            }
            Item {
                Layout.fillWidth: true
            }
            Text {
                Layout.maximumWidth: Math.max(200, root.width - 565)
                elide: Text.ElideRight
                color: s.busy ? "#e5be85" : s.stream && !s.dirty ? "#81daba" : "#bcbaca"
                font.pixelSize: 13
                text: s.emptyPage ? "「" + s.emptyPage + "」需要至少一个可见组件才能推送" : s.busy ? "请先从托盘退出官方 DeepCool 界面" : !s.present ? "离线编辑 · 等待连接设备" : s.sending ? "正在发送首帧…" : s.stream && !s.dirty ? "正在显示 · " + s.onScreen : s.dirty ? "草稿已自动保存 · 待推送" : "已保存上次推送"
            }
            Action {
                id: apply
                objectName: "apply"
                symbol: "send"
                text: s.demo ? "模拟推送" : s.cycle ? "推送轮播" : "推送到水冷屏"
                primary: true
                sz: 14
                implicitHeight: 41
                implicitWidth: 165
                tip: "Ctrl + Enter"
                enabled: !s.diagnostic && !s.emptyPage && s.present && !s.busy && !s.sending && !s.inspecting && backend.stats.available > 0
                onClicked: backend.push()
            }
        }
    }
    SettingsPanel {
        id: settings
    }
    Rectangle {
        z: 10
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20
        color: "#413459"
        radius: 10
        border.color: "#725898"
        width: msg.implicitWidth + 32
        height: 40
        visible: backend.notice.length > 0
        Text {
            id: msg
            text: backend.notice
            font.pixelSize: 13
            color: "#fbf8ff"
            anchors.centerIn: parent
        }
    }
}
