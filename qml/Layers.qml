import QtQuick
import QtQuick.Controls as C
import QtQuick.Layouts

ColumnLayout {
    id: panel
    spacing: 7
    signal editRequested
    readonly property var s: backend.ui
    readonly property bool menuOpen: menu.visible
    readonly property bool dragging: sourceIndex >= 0
    readonly property int rowHeight: height >= 298 ? 31 : 29
    property bool canceled: false
    property int sourceIndex: -1
    property int dropIndex: -1
    property real pointerY: 0
    function updateTarget(y) {
        pointerY = y;
        const at = Math.floor((y + list.contentY - list.originY) / (rowHeight + list.spacing));
        dropIndex = Math.max(0, Math.min(list.count - 1, at));
    }
    function finishDrag(commit) {
        const from = sourceIndex;
        const to = dropIndex;
        sourceIndex = -1;
        dropIndex = -1;
        if (commit && from >= 0 && to >= 0 && from !== to)
            backend.moveLayer(from, to);
    }
    function showMenu(index, pt) {
        if (s.inspecting || index < 0 || index >= list.count)
            return;
        list.forceActiveFocus();
        backend.select(index);
        menu.popup(pt.x, pt.y);
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 3
        Text {
            text: "组件"
            font.pixelSize: 15
            font.weight: Font.DemiBold
            color: "#f4f2fa"
        }
        Text {
            text: panel.s.labels.length
            font.pixelSize: 12
            color: "#a6a6ba"
        }
        Item {
            Layout.fillWidth: true
        }
        Action {
            objectName: "autoArrange"
            text: "自动排版"
            sz: 12
            quiet: true
            tone: "#c7aff8"
            implicitWidth: 58
            implicitHeight: 28
            tip: "排列可见组件，保留锁定位置"
            enabled: !panel.s.inspecting && panel.s.canArrange
            onClicked: backend.action("arrange")
        }
        Action {
            objectName: "addLayer"
            symbol: "plus"
            text: "添加"
            sz: 12
            implicitWidth: panel.width < 180 ? 54 : 62
            implicitHeight: 28
            enabled: !panel.s.inspecting && list.count < panel.s.maxPieces
            onClicked: backend.action("add")
        }
    }

    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Column {
            visible: list.count === 0 && !panel.s.inspecting
            anchors.centerIn: parent
            spacing: 10
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "还没有组件"
                font.pixelSize: 13
                color: "#aaa8bc"
            }
            Action {
                objectName: "firstLayer"
                anchors.horizontalCenter: parent.horizontalCenter
                symbol: "plus"
                text: "添加第一个组件"
                sz: 12
                onClicked: backend.action("add")
            }
        }
        ListView {
            id: list
            objectName: "layerList"
            visible: count > 0
            anchors.fill: parent
            clip: true
            spacing: 2
            boundsBehavior: Flickable.StopAtBounds
            // Keep the pressed delegate alive even during a long edge-scroll.
            cacheBuffer: panel.s.maxPieces * (panel.rowHeight + spacing)
            model: panel.s.labels.length
            currentIndex: panel.s.index
            keyNavigationEnabled: false
            enabled: !panel.s.inspecting
            function reveal() {
                if (!panel.dragging && currentIndex >= 0 && currentIndex < count)
                    positionViewAtIndex(currentIndex, ListView.Contain);
            }
            onCurrentIndexChanged: Qt.callLater(reveal)
            onCountChanged: Qt.callLater(reveal)
            Keys.onDeletePressed: event => {
                if (!panel.dragging && !menu.visible)
                    backend.action("remove");
            }
            Keys.onEscapePressed: {
                panel.canceled = true;
                panel.finishDrag(false);
            }
            Keys.onUpPressed: if (!panel.dragging && currentIndex > 0)
                backend.select(currentIndex - 1)
            Keys.onDownPressed: if (!panel.dragging && currentIndex + 1 < count)
                backend.select(currentIndex + 1)
            C.ScrollIndicator.vertical: C.ScrollIndicator {}
            delegate: Item {
                id: layer
                required property int index
                width: ListView.view.width
                height: panel.rowHeight
                readonly property bool chosen: index === panel.s.index
                readonly property bool hiddenItem: !!panel.s.hidden[index]
                readonly property bool fixed: !!panel.s.locks[index]
                readonly property bool toolsShown: !panel.s.inspecting && !panel.dragging && (chosen || hover.hovered)
                readonly property bool target: panel.dragging && index === panel.dropIndex && index !== panel.sourceIndex
                opacity: panel.sourceIndex === index ? 0.55 : 1
                HoverHandler {
                    id: hover
                }
                Rectangle {
                    anchors.fill: parent
                    radius: 6
                    color: layer.chosen ? "#352d48" : layer.target || (hover.hovered && !panel.dragging) ? "#282931" : "transparent"
                }
                MouseArea {
                    id: hit
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    preventStealing: true
                    property real startY: 0
                    property bool armed: false
                    cursorShape: panel.dragging ? Qt.ClosedHandCursor : layer.fixed ? Qt.PointingHandCursor : Qt.OpenHandCursor
                    onPressed: mouse => {
                        if (mouse.button === Qt.RightButton) {
                            panel.showMenu(layer.index, mapToItem(panel, mouse.x, mouse.y));
                            return;
                        }
                        list.forceActiveFocus();
                        startY = mapToItem(list, mouse.x, mouse.y).y;
                        panel.canceled = false;
                        armed = !layer.fixed;
                    }
                    onPositionChanged: mouse => {
                        if (panel.canceled || !armed || !(mouse.buttons & Qt.LeftButton))
                            return;
                        const y = mapToItem(list, mouse.x, mouse.y).y;
                        if (!panel.dragging && Math.abs(y - startY) >= Qt.styleHints.startDragDistance)
                            panel.sourceIndex = layer.index;
                        if (panel.dragging)
                            panel.updateTarget(y);
                    }
                    onReleased: mouse => {
                        if (mouse.button !== Qt.LeftButton || panel.canceled)
                            return;
                        armed = false;
                        if (panel.dragging) {
                            panel.updateTarget(mapToItem(list, mouse.x, mouse.y).y);
                            panel.finishDrag(true);
                        } else if (containsMouse)
                            backend.select(layer.index);
                    }
                    onCanceled: {
                        armed = false;
                        panel.finishDrag(false);
                    }
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 3
                    spacing: 4
                    Item {
                        Layout.preferredWidth: 18
                        Layout.fillHeight: true
                        Text {
                            anchors.centerIn: parent
                            visible: !handle.visible
                            text: (layer.index + 1).toString().padStart(2, "0")
                            font.family: "Consolas"
                            font.pixelSize: 12
                            color: layer.chosen ? "#c8a4ff" : "#908ea2"
                        }
                        Icon {
                            id: handle
                            anchors.centerIn: parent
                            visible: hover.hovered && !layer.fixed && !panel.s.inspecting
                            symbol: "grip"
                            font.pixelSize: 12
                            color: "#c8a4ff"
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: panel.s.labels[layer.index] || ""
                        font.pixelSize: 13
                        color: layer.hiddenItem ? "#88879a" : layer.chosen ? "#eadcff" : "#dedee8"
                        elide: Text.ElideRight
                    }
                    Text {
                        visible: !layer.toolsShown && !layer.fixed && !layer.hiddenItem
                        Layout.rightMargin: 4
                        text: panel.s.styles[layer.index] || ""
                        font.pixelSize: 11
                        color: "#9a99ab"
                    }
                    Row {
                        visible: !panel.dragging
                        LayerButton {
                            visible: layer.toolsShown || layer.hiddenItem
                            objectName: "visibility_" + layer.index
                            symbol: layer.hiddenItem ? "hide" : "eye"
                            tip: layer.hiddenItem ? "显示组件" : "隐藏组件"
                            tone: layer.hiddenItem ? "#e6b582" : "#c4bcd6"
                            onClicked: backend.layerAction(layer.index, "visibility")
                        }
                        LayerButton {
                            visible: layer.toolsShown || layer.fixed
                            objectName: "lock_" + layer.index
                            symbol: layer.fixed ? "lock" : "unlock"
                            tip: layer.fixed ? "解锁组件" : "锁定组件"
                            tone: layer.fixed ? "#e4c18b" : "#c4bcd6"
                            onClicked: backend.layerAction(layer.index, "lock")
                        }
                        LayerButton {
                            visible: layer.toolsShown
                            objectName: "remove_" + layer.index
                            enabled: !layer.fixed
                            symbol: "trash"
                            tip: "删除组件  Delete"
                            danger: true
                            onClicked: backend.layerAction(layer.index, "remove")
                        }
                    }
                }
                Rectangle {
                    visible: layer.target
                    width: parent.width
                    height: 2
                    radius: 1
                    y: panel.dropIndex > panel.sourceIndex ? parent.height - height : 0
                    color: "#c3a1ff"
                }
            }
            Timer {
                interval: 32
                repeat: true
                running: panel.dragging && (panel.pointerY < 22 || panel.pointerY > list.height - 22)
                onTriggered: {
                    const dy = panel.pointerY < 22 ? -7 : 7;
                    const last = list.originY + list.contentHeight - list.height;
                    list.contentY = Math.max(list.originY, Math.min(last, list.contentY + dy));
                    panel.updateTarget(panel.pointerY);
                }
            }
        }
    }

    component LayerButton: Action {
        quiet: true
        width: panel.width < 180 ? 22 : 25
        height: 26
        sz: 11
        focusPolicy: Qt.NoFocus
    }
    component Entry: C.MenuItem {
        id: entry
        required property string operation
        required property string glyph
        property string hint: ""
        objectName: "menu_" + operation
        implicitHeight: 32
        hoverEnabled: true
        opacity: enabled ? 1 : 0.4
        contentItem: RowLayout {
            spacing: 10
            Icon {
                Layout.leftMargin: 6
                symbol: entry.glyph
                font.pixelSize: 14
                color: caption.color
            }
            Text {
                id: caption
                Layout.fillWidth: true
                text: entry.text
                color: entry.operation === "remove" ? "#ff9aab" : "#ebe8f6"
                font.pixelSize: 13
            }
            Text {
                Layout.rightMargin: 7
                text: entry.hint
                color: "#a8a3b8"
                font.pixelSize: 11
            }
        }
        background: Rectangle {
            radius: 5
            color: entry.highlighted || entry.hovered ? entry.operation === "remove" ? "#492b39" : "#3b324e" : "transparent"
        }
        onTriggered: {
            if (operation === "edit")
                Qt.callLater(panel.editRequested);
            else
                backend.action(operation);
        }
    }
    C.Menu {
        id: menu
        objectName: "layerMenu"
        parent: panel
        width: 186
        margins: 8
        padding: 5
        background: Rectangle {
            color: "#22232d"
            border.color: "#484456"
            radius: 9
        }
        Entry {
            text: "编辑组件"
            operation: "edit"
            glyph: "edit"
            enabled: !panel.s.itemLocked
        }
        Entry {
            text: "复制组件"
            operation: "duplicate"
            glyph: "copy"
            hint: "Ctrl+D"
            enabled: list.count < panel.s.maxPieces
        }
        Entry {
            text: panel.s.itemHidden ? "显示组件" : "隐藏组件"
            operation: "visibility"
            glyph: panel.s.itemHidden ? "eye" : "hide"
        }
        Entry {
            text: panel.s.itemLocked ? "解锁组件" : "锁定组件"
            operation: "lock"
            glyph: panel.s.itemLocked ? "unlock" : "lock"
        }
        C.MenuSeparator {
            contentItem: Rectangle {
                implicitHeight: 1
                color: "#3a3945"
            }
        }
        Entry {
            text: "上移一层"
            operation: "up"
            glyph: "arrowUp"
            enabled: !panel.s.itemLocked && panel.s.index < list.count - 1
        }
        Entry {
            text: "下移一层"
            operation: "down"
            glyph: "arrowDown"
            enabled: !panel.s.itemLocked && panel.s.index > 0
        }
        C.MenuSeparator {
            contentItem: Rectangle {
                implicitHeight: 1
                color: "#3a3945"
            }
        }
        Entry {
            text: "删除组件"
            operation: "remove"
            glyph: "trash"
            hint: "Delete"
            enabled: !panel.s.itemLocked
        }
    }
}
