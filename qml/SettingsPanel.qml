import QtQuick
import QtQuick.Controls as C
import QtQuick.Layouts

C.Popup {
    id: settings
    readonly property var s: backend.ui
    parent: C.Overlay.overlay
    anchors.centerIn: parent
    objectName: "settingsPanel"
    property int tab: 0
    width: 534
    height: Math.min(698, parent.height - 24)
    modal: true
    focus: true
    padding: 22
    C.Overlay.modal: Rectangle {
        color: "#99080910"
    }
    background: Rectangle {
        color: "#1d1e27"
        radius: 15
        border.color: "#494953"
    }
    component Pref: RowLayout {
        id: pref
        property string label
        property string field
        Layout.fillWidth: true
        Text {
            text: pref.label
            font.pixelSize: 14
            color: "#e8e7ee"
            Layout.fillWidth: true
        }
        Toggle {
            value: !!settings.s[pref.field]
            onClicked: backend.configure(pref.field, !value)
        }
    }
    component Divider: Rectangle {
        Layout.fillWidth: true
        height: 1
        color: "#363742"
        Layout.topMargin: 4
        Layout.bottomMargin: 4
    }
    contentItem: ColumnLayout {
        spacing: 9
        RowLayout {
            Text {
                text: "设置"
                font.pixelSize: 19
                font.weight: Font.DemiBold
                color: "white"
            }
            Item {
                Layout.fillWidth: true
            }
            Action {
                symbol: "close"
                quiet: true
                tip: "关闭"
                onClicked: settings.close()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 5
            Repeater {
                model: ["常规与显示", "后台服务", "传感器诊断"]
                Action {
                    required property string modelData
                    required property int index
                    objectName: "settingsTab_" + index
                    quiet: true
                    chosen: settings.tab === index
                    text: modelData
                    Layout.fillWidth: true
                    implicitWidth: 120
                    onClicked: settings.tab = index
                }
            }
        }
        MonitorPanel {
            Layout.fillHeight: true
            Layout.fillWidth: true
            diagnostics: settings.tab === 2
            visible: settings.tab !== 0
        }
        Flickable {
            id: scroll
            visible: settings.tab === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: inner.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            C.ScrollBar.vertical: C.ScrollBar {}
            ColumnLayout {
                id: inner
                width: scroll.width - 6
                spacing: 8
                Pref {
                    field: "autoStart"
                    label: "登录 Windows 后自动启动编辑器"
                    enabled: !settings.s.demo && !settings.s.diagnostic
                }
                Pref {
                    visible: settings.s.autoStart
                    field: "visibleAtLogin"
                    label: "登录时显示主窗口"
                    enabled: !settings.s.demo && !settings.s.diagnostic
                }
                Pref {
                    field: "tray"
                    label: "关闭主窗口后留在系统托盘"
                    enabled: settings.s.trayAvailable
                }

                Divider {}
                RowLayout {
                    Text {
                        text: "屏幕亮度"
                        font.pixelSize: 14
                        color: "#ededf4"
                        Layout.fillWidth: true
                    }
                    Text {
                        text: settings.s.light + "%"
                        font.pixelSize: 14
                        color: "#c4a6fe"
                    }
                }
                C.Slider {
                    id: slider
                    Layout.fillWidth: true
                    from: 10
                    to: 100
                    stepSize: 1
                    value: settings.s.light
                    onMoved: backend.configure("light", Math.round(value))
                    background: Rectangle {
                        x: slider.leftPadding
                        y: slider.topPadding + slider.availableHeight / 2 - 2
                        implicitHeight: 4
                        implicitWidth: 200
                        width: slider.availableWidth
                        height: 4
                        color: "#383947"
                        radius: 2
                        Rectangle {
                            width: slider.visualPosition * parent.width
                            height: parent.height
                            radius: 2
                            color: "#c09cf8"
                        }
                    }
                    handle: Rectangle {
                        width: 16
                        height: 16
                        radius: 8
                        color: "#eadcfe"
                        x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
                        y: slider.topPadding + slider.availableHeight / 2 - height / 2
                    }
                }
                RowLayout {
                    Text {
                        text: "多页自动轮播"
                        font.pixelSize: 14
                        color: "#ededf4"
                        Layout.fillWidth: true
                    }
                    Toggle {
                        value: settings.s.cycle
                        onClicked: backend.configure("cycle", !value)
                    }
                }
                GridLayout {
                    visible: settings.s.cycle
                    Layout.fillWidth: true
                    columns: 3
                    rowSpacing: 6
                    columnSpacing: 6
                    Repeater {
                        model: settings.s.library.length
                        C.AbstractButton {
                            id: pageChoice
                            required property int index
                            readonly property int tid: settings.s.library[index] ?? 0
                            readonly property int pos: settings.s.playIds.indexOf(tid)
                            Layout.fillWidth: true
                            Layout.preferredWidth: 120
                            implicitHeight: 34
                            hoverEnabled: true
                            background: Rectangle {
                                color: pageChoice.pos >= 0 ? "#3f3058" : pageChoice.hovered ? "#31323e" : "#262732"
                                border.color: pageChoice.pos >= 0 ? "#8868bb" : "#3c3d4b"
                                radius: 7
                            }
                            contentItem: Text {
                                leftPadding: 6
                                rightPadding: 6
                                verticalAlignment: Text.AlignVCenter
                                horizontalAlignment: Text.AlignHCenter
                                color: pageChoice.pos >= 0 ? "#e4d4ff" : "#d6d4e3"
                                font.pixelSize: 12
                                elide: Text.ElideRight
                                text: (pageChoice.pos >= 0 ? (pageChoice.pos + 1) + "  " : "") + (settings.s.themes[pageChoice.tid] || "")
                            }
                            onClicked: backend.rotatePage(tid)
                        }
                    }
                }
                RowLayout {
                    visible: settings.s.cycle
                    Text {
                        text: "每页停留时间"
                        font.pixelSize: 13
                        color: "#c7c6d5"
                        Layout.fillWidth: true
                    }
                    NumberBox {
                        caption: "秒"
                        low: 5
                        high: 300
                        number: settings.s.period
                        onCommit: r => backend.configure("period", r)
                    }
                }
                Text {
                    text: settings.s.cycle ? "推送后按编号顺序轮播。取消再选择可将主题排到末尾。" : "亮度随下一次推送生效。关闭轮播时只推送当前主题。"
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.pixelSize: 12
                    color: "#b1b0c3"
                    lineHeight: 1.4
                }
                Divider {}
                Text {
                    text: "传感器  ·  " + backend.stats.available + " / " + settings.s.metrics.length + " 可用"
                    font.pixelSize: 14
                    color: "#e8e6f0"
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.pixelSize: 12
                    color: "#b1b0c3"
                    lineHeight: 1.45
                    text: settings.s.demo ? "演示模式使用示例数据，不写入 USB、启动项或正式配置。" : "前往「后台服务」设置独立运行。可在「传感器诊断」核对每一项读数及其来源。"
                }
            }
        }
        RowLayout {
            Action {
                symbol: "power"
                text: settings.s.installed ? "退出编辑器" : "退出 DPcool"
                quiet: true
                onClicked: backend.action("quit")
            }
            Item {
                Layout.fillWidth: true
            }
            Action {
                text: "完成"
                primary: true
                implicitWidth: 90
                onClicked: settings.close()
            }
        }
    }
}
