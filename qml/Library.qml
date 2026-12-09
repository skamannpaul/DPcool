import QtQuick
import QtQuick.Controls as C
import QtQuick.Layouts
import DPcool

Rectangle {
    id: library
    color: "#191a21"
    readonly property var s: backend.ui
    Rectangle {
        anchors.right: parent.right
        height: parent.height
        width: 1
        color: "#30313a"
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 15
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Text {
                text: "主题"
                font.pixelSize: 15
                font.weight: Font.DemiBold
                color: "#f6f4fc"
            }
            Text {
                text: library.s.themes.length
                color: "#aba7be"
                font.pixelSize: 12
            }
            Item {
                Layout.fillWidth: true
            }
            Action {
                symbol: "grid"
                text: "主题库"
                sz: 12
                quiet: true
                implicitWidth: 72
                tip: "浏览全部主题与收藏"
                onClicked: library.openLibrary()
            }
            Action {
                symbol: "save"
                quiet: true
                tip: "复制并另存为我的主题"
                enabled: !library.s.inspecting
                onClicked: library.ask("copy")
            }
        }
        ListView {
            id: quick
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(130, Math.min(282, library.height * .405))
            clip: true
            spacing: 6
            boundsBehavior: Flickable.StopAtBounds
            model: library.s.library.length
            currentIndex: library.s.library.indexOf(library.s.active)
            onCurrentIndexChanged: Qt.callLater(function () {
                if (quick.currentIndex >= 0)
                    quick.positionViewAtIndex(quick.currentIndex, ListView.Contain);
            })
            C.ScrollIndicator.vertical: C.ScrollIndicator {}
            delegate: C.AbstractButton {
                id: tile
                required property int index
                readonly property int tid: library.s.library[index] ?? 0
                readonly property bool current: library.s.active === tid
                width: ListView.view.width
                height: library.height < 570 ? 55 : 64
                hoverEnabled: true
                Accessible.name: library.s.themes[tid] || ""
                background: Rectangle {
                    radius: 8
                    color: tile.current ? "#302641" : tile.hovered ? "#2a2934" : "#21222b"
                    border.color: tile.current ? "#ad88f6" : "#31323d"
                }
                contentItem: RowLayout {
                    spacing: 8
                    Lcd {
                        studio: backend
                        preview: tile.tid
                        Layout.leftMargin: 8
                        Layout.preferredWidth: library.width < 210 ? 47 : 60
                        Layout.preferredHeight: width * .75
                    }
                    ColumnLayout {
                        spacing: 2
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            text: (library.s.themes[tile.tid] || "").replace(" · 8", "")
                            color: tile.current ? "#efdcff" : "#e9e9f2"
                            font.pixelSize: 13
                            font.weight: Font.Medium
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: (library.s.counts[tile.tid] || 0) + " 项" + (tile.tid >= library.s.builtins ? " · 自定义" : "")
                            color: tile.current ? "#c4a2f2" : "#a1a0b1"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }
                    Star {
                        tid: tile.tid
                        Layout.rightMargin: 3
                    }
                }
                onClicked: backend.choose(tid)
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: library.s.custom && !library.s.inspecting
            Action {
                symbol: "edit"
                text: "重命名"
                sz: 12
                Layout.fillWidth: true
                implicitHeight: 28
                onClicked: library.ask("rename")
            }
            Action {
                symbol: "trash"
                danger: true
                tip: "删除自定义主题"
                implicitHeight: 28
                onClicked: library.ask("delete")
            }
        }
        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: "#30313b"
            Layout.topMargin: 9
            Layout.bottomMargin: 4
        }
        Layers {
            id: layers
            Layout.fillWidth: true
            Layout.fillHeight: true
            onEditRequested: library.editRequested()
        }
    }

    signal editRequested
    readonly property bool dialogOpen: gallery.visible || naming.visible || layers.menuOpen || layers.dragging
    function closeLibrary() {
        gallery.close();
    }
    function openLibrary() {
        gallery.category = 0;
        gallery.open();
        grid.positionViewAtBeginning();
    }
    function ask(kind) {
        naming.kind = kind;
        naming.problem = false;
        const base = library.s.themes[library.s.active] || "";
        let k = 1;
        let proposal = base.slice(0, 16) + " 副本";
        while (library.s.themes.indexOf(proposal) >= 0)
            proposal = base.slice(0, 16) + " 副本 " + (++k);
        editor.text = kind === "copy" ? proposal : base;
        naming.open();
    }
    component Star: C.AbstractButton {
        id: star
        required property int tid
        readonly property bool marked: library.s.fav.indexOf(tid) >= 0
        implicitWidth: 26
        implicitHeight: 32
        hoverEnabled: true
        Accessible.name: marked ? "取消收藏" : "收藏主题"
        contentItem: Text {
            font.family: "Segoe UI Symbol"
            font.pixelSize: 17
            text: star.marked ? "★" : "☆"
            color: star.marked ? "#ffc774" : star.hovered ? "#ffe4bb" : "#9894aa"
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
        }
        onClicked: backend.favorite(tid)
    }
    C.Popup {
        id: gallery
        parent: C.Overlay.overlay
        property int category: 0
        readonly property var ids: category === 0 ? library.s.library : category === 1 ? library.s.fav : category === 3 ? library.s.gameIds : library.s.library.filter(function (n) {
            return n >= library.s.builtins;
        })
        anchors.centerIn: parent
        width: Math.min(1080, parent.width - 46)
        height: Math.min(740, parent.height - 46)
        modal: true
        focus: true
        padding: 20
        C.Overlay.modal: Rectangle {
            color: "#b007080e"
        }
        background: Rectangle {
            color: "#1b1c23"
            border.color: "#43434e"
            radius: 16
        }
        contentItem: ColumnLayout {
            spacing: 14
            RowLayout {
                Text {
                    text: "主题库"
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                    color: "#faf8ff"
                }
                Item {
                    Layout.fillWidth: true
                }
                Repeater {
                    model: ["全部", "收藏", "我的", "游戏"]
                    Action {
                        required property string modelData
                        required property int index
                        text: modelData + "  " + [library.s.library.length, library.s.fav.length, library.s.library.length - library.s.builtins, library.s.gameIds.length][index]
                        chosen: gallery.category === index
                        quiet: true
                        onClicked: {
                            gallery.category = index;
                            grid.positionViewAtBeginning();
                        }
                    }
                }
                Action {
                    tip: "关闭"
                    symbol: "close"
                    quiet: true
                    Layout.leftMargin: 12
                    onClicked: gallery.close()
                }
            }
            GridView {
                id: grid
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: gallery.visible ? gallery.ids.length : 0
                cellWidth: Math.floor(width / 5)
                cellHeight: Math.round(cellWidth * .75) + 41
                boundsBehavior: Flickable.StopAtBounds
                C.ScrollBar.vertical: C.ScrollBar {}
                Text {
                    visible: grid.count === 0
                    anchors.centerIn: parent
                    color: "#b9b7ca"
                    font.pixelSize: 14
                    text: gallery.category === 1 ? "点击主题旁的星标即可收藏" : "选择主题后，点击左侧保存图标另存为自定义主题"
                }
                delegate: Item {
                    id: cell
                    required property int index
                    readonly property int tid: gallery.ids[index] ?? 0
                    width: grid.cellWidth
                    height: grid.cellHeight
                    C.AbstractButton {
                        id: card
                        anchors.fill: parent
                        anchors.margins: 5
                        hoverEnabled: true
                        Accessible.name: library.s.themes[cell.tid] || ""
                        background: Rectangle {
                            radius: 10
                            color: library.s.active === cell.tid ? "#352b47" : card.hovered ? "#32323e" : "#252631"
                            border.color: library.s.active === cell.tid ? "#c3a2ff" : "#383947"
                        }
                        contentItem: ColumnLayout {
                            spacing: 2
                            Lcd {
                                studio: backend
                                preview: cell.tid
                                Layout.fillWidth: true
                                Layout.leftMargin: 10
                                Layout.topMargin: 10
                                Layout.rightMargin: 10
                                Layout.preferredHeight: width * .75
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.leftMargin: 10
                                Layout.rightMargin: 5
                                Text {
                                    Layout.fillWidth: true
                                    color: "#f5f3fc"
                                    text: library.s.themes[cell.tid] || ""
                                    font.pixelSize: 13
                                    elide: Text.ElideRight
                                }
                                Text {
                                    color: "#ada9bd"
                                    text: (library.s.counts[cell.tid] || 0) + " 项"
                                    font.pixelSize: 12
                                }
                                Star {
                                    tid: cell.tid
                                }
                            }
                        }
                        onClicked: {
                            backend.choose(cell.tid);
                            gallery.close();
                        }
                    }
                }
            }
            Text {
                text: "缩略图使用示例数据。选择后可继续编辑，推送时再应用到水冷屏。"
                color: "#aeacbd"
                font.pixelSize: 12
                Layout.leftMargin: 5
            }
        }
    }
    C.Popup {
        id: naming
        property string kind: "copy"
        property bool problem: false
        parent: C.Overlay.overlay
        anchors.centerIn: parent
        width: 385
        height: kind === "delete" ? 162 : 195
        padding: 20
        modal: true
        focus: true
        C.Overlay.modal: Rectangle {
            color: "#a008090d"
        }
        background: Rectangle {
            radius: 12
            color: "#20212b"
            border.color: "#484956"
        }
        onOpened: if (kind !== "delete") {
            editor.forceActiveFocus();
            editor.selectAll();
        }
        function submit() {
            if (kind === "delete") {
                backend.removeCustom();
                close();
                return;
            }
            let ok = kind === "copy" ? backend.copyTheme(editor.text) : backend.renameTheme(editor.text);
            if (ok)
                close();
            else
                problem = true;
        }
        contentItem: ColumnLayout {
            spacing: 10
            Text {
                text: naming.kind === "copy" ? "另存为我的主题" : naming.kind === "delete" ? "删除此自定义主题？" : "重命名主题"
                font.pixelSize: 17
                font.weight: Font.DemiBold
                color: "#f9f7ff"
            }
            C.TextField {
                id: editor
                visible: naming.kind !== "delete"
                Layout.fillWidth: true
                implicitHeight: 39
                maximumLength: 24
                color: "#fff"
                selectByMouse: true
                padding: 9
                background: Rectangle {
                    color: "#15161e"
                    radius: 7
                    border.color: "#b994ef"
                }
                onAccepted: naming.submit()
            }
            Text {
                text: naming.kind === "delete" ? "已推送的画面会保留，删除操作无法撤销。" : naming.problem ? "名称不能为空或与现有主题重复" : "修改副本不会影响原主题。"
                color: naming.problem ? "#ffa7a5" : "#bab7c9"
                font.pixelSize: 12
            }
            RowLayout {
                Item {
                    Layout.fillWidth: true
                }
                Action {
                    text: "取消"
                    quiet: true
                    onClicked: naming.close()
                }
                Action {
                    text: naming.kind === "delete" ? "删除" : "保存"
                    primary: naming.kind !== "delete"
                    danger: naming.kind === "delete"
                    implicitWidth: 80
                    onClicked: naming.submit()
                }
            }
        }
    }
}
