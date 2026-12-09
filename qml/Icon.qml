import QtQuick

Text {
    property string symbol: ""
    readonly property var glyphs: ({
            gear: "\uE713",
            undo: "\uE7A7",
            redo: "\uE7A6",
            plus: "\uE710",
            close: "\uE711",
            down: "\uE70D",
            up: "\uE70E",
            arrowDown: "\uE74B",
            arrowUp: "\uE74A",
            trash: "\uE74D",
            copy: "\uE8C8",
            reset: "\uE72C",
            grid: "\uE80A",
            send: "\uE724",
            display: "\uE7F4",
            check: "\uE73E",
            edit: "\uE70F",
            stack: "\uE81E",
            eye: "\uE7B3",
            hide: "\uED1A",
            lock: "\uE72E",
            unlock: "\uE785",
            grip: "\uE700",
            bolt: "\uE945",
            rotate: "\uE7AD",
            chart: "\uE9D9",
            info: "\uE946",
            plug: "\uE88E",
            fit: "\uE9A6",
            save: "\uE74E",
            sync: "\uE895",
            power: "\uE7E8",
            expand: "\uE740",
            arrow: "\uE76C"
        })
    text: glyphs[symbol] || ""
    font.family: "Segoe MDL2 Assets"
    font.pixelSize: 16
    color: "#b2b3c0"
    verticalAlignment: Text.AlignVCenter
    horizontalAlignment: Text.AlignHCenter
}
