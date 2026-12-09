#include "render.h"
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <algorithm>

namespace dp {
// Each datum has its own edit rectangle. Slots survive drag, reorder, deletion and copies.
Page gamePreset(int theme, int rotation) {
    Page p{theme, rotation, {}};
    p.night = theme == GameFps;
    p.clock = {.date = true, .weekday = true, .seconds = true};
    const bool tall = p.size().width() == 240;
    const int w = p.size().width(), h = p.size().height(), half = w / 2;
    auto add = [&](const QString &key, int style, int x, int y, int width, int height) {
        Piece item{key, style, {x, y, width, height}};
        item.limits = limitsFor(key);
        item.slot = int(p.items.size());
        p.items << item;
    };
    const int head = tall ? 24 : 22;
    add("clock", Inline, 0, 0, w, head);
    auto footer = [&](int y, const QString &left, const QString &right) {
        const int height = tall ? (h - y) / 2 : h - y;
        add(left, Inline, 0, y, tall ? w : half, height);
        add(right, Inline, tall ? 0 : half, tall ? y + height : y, tall ? w : half, height);
    };
    if (theme == GameVram) {
        const int grid = tall ? 158 : 133, middle = tall ? 214 : 179, bottom = tall ? 250 : 209;
        const int sub = tall ? 32 : 25;
        add("gpu.mem", Gauge, 0, head, half, grid - head);
        add("game.fps", Headline, half, head, half, grid - head - 2 * sub);
        add("game.low", Inline, half, grid - 2 * sub, half, sub);
        add("game.ms", Inline, half, grid - sub, half, sub);
        for (int j = 0; j < 2; ++j) {
            const QString dev = j ? "cpu." : "gpu.";
            const int y = j ? middle : grid, row = j ? bottom - middle : middle - grid;
            const int first = tall ? 96 : 122, second = tall ? 161 : 211;
            add(dev + "load", Number, 0, y, first, row);
            add(dev + "temp", Number, first, y, second - first, row);
            add(dev + "power", Number, second, y, w - second, row);
        }
        footer(bottom, "gpu.free", "ram.used");
    } else if (theme == GameFps) {
        const int mem = tall ? 94 : 88, grid = tall ? 156 : 141, bottom = tall ? 244 : 203;
        const int split = tall ? 140 : 201;
        add("game.fps", Headline, 0, head, split, mem - head);
        add("game.low", Inline, split, head, w - split, (mem - head) / 2);
        add("game.ms", Inline, split, (mem + head) / 2, w - split, (mem - head) / 2);
        add("gpu.used", Meter, 0, mem, w, grid - mem);
        for (int j = 0; j < 2; ++j) {
            const QString dev = j ? "cpu." : "gpu.";
            const int x = j * half, line = grid + (tall ? 36 : 29);
            add(dev + "load", Meter, x, grid, half, line - grid);
            add(dev + "temp", Number, x, line, half / 2, bottom - line);
            add(dev + "power", Number, x + half / 2, line, half / 2, bottom - line);
        }
        footer(bottom, "ram.used", "fan.pump");
    } else {
        const int mem = tall ? 148 : 121, row = tall ? 40 : 33, bottom = tall ? 254 : 212;
        for (int j = 0; j < 2; ++j) {
            const QString dev = j ? "cpu." : "gpu.";
            const int x = j * half, line = tall ? 60 : 53, clock = tall ? 114 : 94;
            add(dev + "load", Meter, x, head, half, line - head);
            add(dev + "temp", Headline, x, line, half * 3 / 5, clock - line);
            add(dev + "power", Number, x + half * 3 / 5, line, half * 2 / 5, clock - line);
            add(dev + "clock", Inline, x, clock, half, mem - clock);
        }
        add("gpu.used", Meter, 0, mem, w, row);
        add("ram.used", Meter, 0, mem + row, w, row);
        add("gpu.free", Inline, 0, mem + 2 * row, half, bottom - mem - 2 * row);
        add("ram.free", Inline, half, mem + 2 * row, half, bottom - mem - 2 * row);
        footer(bottom, "fan.pump", "pair.power");
    }
    return p;
}

namespace {
const QColor black("#141615"), white("#f5f6f2"), yellow("#fffa00");
struct Console {
    QPainter &p;
    const Page &page;
    const Values &v;
    const QDateTime &now;
    const QColor ink = page.night ? white : black;
    const QColor paper = page.night ? QColor("#191b1b") : QColor("#f4f4f0");
    const QColor plate = page.night ? QColor("#222525") : QColor("#ffffff");
    const QColor muted = page.night ? QColor("#b8bdb9") : QColor("#565a57");
    const QColor rule = page.night ? QColor("#505450") : QColor("#bfc3be");
    const QColor track = page.night ? QColor("#3d413f") : QColor("#d5d9d4");
    const bool alert = v.contains("gpu.mem") && v.value("gpu.mem") >= page.vramAlert;

    void block(double x, double y, double w, double h, QColor color) {
        if (w > 0 && h > 0)
            p.fillRect(QRectF(x, y, w, h), color);
    }
    void text(double x, double y, double w, double h, QString value, double px, QColor color,
              Qt::Alignment align = Qt::AlignLeft, bool large = false) {
        if (w < 2 || h < 2 || value.isEmpty())
            return;
        QFont f(large ? "Arial Black" : "Microsoft YaHei UI");
        f.setPixelSize(qMax(6, qRound(px)));
        f.setWeight(large ? QFont::Black : QFont::Bold);
        if (large)
            f.setLetterSpacing(QFont::AbsoluteSpacing, px * .045);
        f.setHintingPreference(QFont::PreferNoHinting);
        const auto box = QFontMetricsF(f).tightBoundingRect(value);
        if (box.isEmpty())
            return;
        const double sy = std::min({1., h / box.height(), w / box.width() * 1.27});
        const double sx = qMin(sy, w / box.width());
        const double dx = (w - box.width() * sx) * (align & Qt::AlignRight     ? 1.
                                                    : align & Qt::AlignHCenter ? .5
                                                                               : 0.);
        p.save();
        p.setPen(color);
        p.setFont(f);
        p.translate(x + dx, y + (h - box.height() * sy) / 2.);
        p.scale(sx, sy);
        if (large) {
            QPainterPath shape;
            shape.addText(QPointF(-box.x(), -box.y()), f, value);
            p.setBrush(color);
            p.setPen(QPen(color, qBound(.4, px * .042, 2.5), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPath(shape);
        } else
            p.drawText(QPointF(-box.x(), -box.y()), value);
        p.restore();
    }
    void hatch(double x, double y, double w, double h, QColor color) {
        p.save();
        p.setClipRect(QRectF(x, y, w, h), Qt::IntersectClip);
        p.setPen(QPen(color, 1.35));
        for (double a = x - h; a < x + w; a += 5)
            p.drawLine(QPointF(a, y + h), QPointF(a + h * .65, y));
        p.restore();
    }
    void tag(double x, double y, double w, double h, const QString &s, QColor bg, QColor fg) {
        block(x, y, w, h, bg);
        text(x + 3, y + 1, w - 6, h - 2, s, 12, fg, Qt::AlignHCenter);
    }
    void bar(double x, double y, double w, double h, int n, const QString &key, QColor fg, QColor bg) {
        if (w < 4 || h < 1 || !v.contains(key))
            return;
        const double step = (w + 1.5) / n, amount = qBound(0., v.value(key) / 100., 1.) * n;
        for (int i = 0; i < n; ++i) {
            const double left = x + step * i;
            block(left, y, step - 1.5, h, bg);
            block(left, y, (step - 1.5) * qBound(0., amount - i, 1.), h, fg);
        }
    }
    QString val(const QString &key) const { return format(*findMetric(key), v); }
    QString amount(const QString &key) const {
        return val(key) + (v.contains(key) ? findMetric(key)->unit : QString());
    }
    QString capacity(bool gpu) const {
        const QString dev = gpu ? "gpu." : "ram.";
        if (!v.contains(dev + "used"))
            return "—";
        QString total;
        if (v.contains(dev + "total")) {
            const double n = v.value(dev + "total");
            total = " / " + QString::number(n, 'f', std::abs(n - std::round(n)) < .05 ? 0 : 1);
        }
        return val(dev + "used") + total + " GB";
    }
    void reading(QRectF r, const QString &key, int px, QColor fg) {
        const QString unit = v.contains(key) ? findMetric(key)->unit : QString();
        double uw = unit.isEmpty() ? 0. : qMin(.4 * r.width(), 3. + unit.size() * qBound(6., px * .38, 10.));
        text(r.x(), r.y(), r.width() - uw - 2, r.height(), val(key), px, fg, Qt::AlignRight, true);
        text(r.right() - uw, r.y() + r.height() * .12, uw, r.height() * .85, unit, qBound(11., px * .61, 19.), fg,
             Qt::AlignRight);
    }
    void dial(double w, double h, const QString &label, QColor fg) {
        const double radius = qMin((w - 12) / 2., (h - 5) * .50);
        const QPointF c(w / 2, h * .535);
        const double filled = qBound(0., v.value("gpu.mem") / 100., 1.) * 40;
        p.save();
        p.setBrush(Qt::NoBrush);
        const auto arc = [&](double start, double span, double r, double width, QColor col) {
            p.setPen(QPen(col, width, Qt::SolidLine, Qt::FlatCap));
            p.drawArc(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), qRound(-start * 16), qRound(-span * 16));
        };
        for (int k = 0; k < 40; ++k) {
            const double a = 139 + k * 6.55;
            arc(a, 5.05, radius * .91, radius * .17, track);
            if (k < filled)
                arc(a, 5.05 * qMin(1., filled - k), radius * .91, radius * .17, fg);
            if (k % 5 == 0)
                arc(a, 1.2, radius * 1.055, radius * .055, muted);
        }
        p.restore();
        text(w * .23, h * .265, w * .54, h * .16, label, 11, muted, Qt::AlignHCenter);
        const double tw = radius * 1.34;
        if (alert)
            block((w - tw) / 2, h * .425, tw, h * .28, yellow);
        text((w - tw) / 2 + 1, h * .43, tw - 2, h * .26, amount("gpu.mem"), 32, alert ? black : fg,
             Qt::AlignHCenter, true);
        hatch(w / 2 - 11, h * .74, 22, 4, muted);
        text(w * .13, h * .828, w * .74, h * .15, capacity(true), 14, ink, Qt::AlignHCenter);
    }
    void clockBar(double w, double h, const QString &badge, const QString &title, QColor fg) {
        block(0, 0, w, h, black);
        auto parts = page.clock.text(now);
        const int pad = w >= 180 ? 8 : 3;
        const int timeWidth = parts.seconds.isEmpty() ? 43 : 63;
        auto dateWidth = [&] { return parts.date.isEmpty() ? 0 : parts.date.size() > 5 ? 71 : 36; };
        auto groupWidth = [&] {
            return timeWidth + dateWidth() + (parts.weekday.isEmpty() ? 0 : 25) +
                   (!parts.date.isEmpty() && !parts.weekday.isEmpty() ? 7 : 0) +
                   (!parts.date.isEmpty() || !parts.weekday.isEmpty() ? 10 : 0);
        };
        // Even the long date fits a 240 px portrait header. Only drop fields on hand-shrunk pieces.
        const int available = int(w) - 2 * pad;
        if (groupWidth() > available && parts.date.size() > 5)
            parts.date = parts.date.right(5);
        if (groupWidth() > available)
            parts.weekday.clear();
        if (groupWidth() > available)
            parts.date.clear();
        if (available < timeWidth) {
            text(pad, 0, available, h, parts.time + parts.seconds, 14, fg, Qt::AlignRight);
            return;
        }
        // Keep the title when four Chinese glyphs fit. Shrink the decoration before the clock.
        constexpr int titleRoom = 7 + 48 + 5;
        const int spare = available - groupWidth();
        const bool showTitle = spare >= 46 + titleRoom;
        const int room = spare - (showTitle ? titleRoom : 5);
        const int badgeWidth = room >= 59 + 31 ? 59 : room >= 43 ? qMin(46, room) : 0;
        const int decor = room - badgeWidth;
        const int stripes = decor >= 31 ? 23 : decor >= 20 ? 12 : 0;
        const int right = int(w) - pad - (stripes ? stripes + 8 : 0);
        const int start = right - groupWidth();
        if (badgeWidth) {
            tag(pad, 3, badgeWidth, h - 6, badge, yellow, black);
            const int x = pad + badgeWidth + 7;
            if (showTitle)
                text(x, 0, start - x - 5, h, title, 12, white);
        }
        if (stripes)
            hatch(w - pad - stripes, h / 2 - 5, stripes, 10, white);
        const QColor secondary("#c7cdc9");
        if (!parts.date.isEmpty())
            text(start, 0, dateWidth(), h, parts.date, 12, secondary);
        if (!parts.weekday.isEmpty())
            text(right - timeWidth - 35, 0, 25, h, parts.weekday, 12, secondary);
        // Reserve fixed digit columns so adjacent labels never move as the time changes.
        text(right - timeWidth, 0, 43, h, parts.time, 14, fg, Qt::AlignRight);
        if (!parts.seconds.isEmpty())
            text(right - 19, 0, 19, h, parts.seconds, 12, fg, Qt::AlignRight);
    }
    void cell(const Piece &e, const Piece &base, bool footer) {
        const double w = e.box.width(), h = e.box.height();
        const QString k = e.key;
        const bool gpu = k.startsWith("gpu."), grid = page.theme == GameVram;
        const bool hardware = page.theme == GameHardware;
        const bool warn = alert && k == "gpu.free";
        const bool dark = (footer && page.theme != GameFps) || base.key == "clock";
        const QColor fg = e.limits.enabled && powerKey(k) && v.contains(k)
                              ? powerColor(e.limits, v.value(k), !page.night && !dark)
                          : e.accent.isValid() ? e.accent
                          : dark               ? white
                                               : ink;
        const auto name = [&](QString fallback) { return e.label.isEmpty() ? fallback : e.label; };
        if (base.key == "clock") {
            clockBar(w, h, grid ? "// GAME" : hardware ? "// SYS" : "// FPS",
                     name(grid ? "游戏监控" : hardware ? "硬件全览" : "帧率监控"), fg);
        } else if (footer || k == "gpu.free" || k == "ram.free") {
            const QColor bg = warn ? yellow : dark ? black : footer ? paper : track;
            const QColor color = warn ? black : fg;
            block(0, 0, w, h, bg);
            if (footer && !dark)
                block(0, 0, w, 1, ink);
            if (base.box.x() && !warn)
                block(0, 6, 1, h - 12, dark ? QColor("#555955") : rule);
            QString label = findMetric(k)->name;
            if (k == "gpu.free")
                label = warn ? "显存仅余" : "显存剩余";
            if (k == "ram.free")
                label = "内存剩余";
            if (k == "ram.used")
                label = "内存";
            if (k == "fan.pump")
                label = "水泵";
            if (k == "gpu.fan")
                label = "显卡风扇";
            if (k == "pair.power")
                label = "CPU+GPU";
            const double cut = k == "ram.used" && e.label.isEmpty() ? w * .255 : w * .44;
            text(8, 2, cut - 10, h - 4, name(label), 12, warn ? black : dark ? white : ink);
            if (k == "ram.used")
                text(cut, 1, w - cut - 9, h - 2, capacity(false), 15, color, Qt::AlignRight);
            else
                reading({cut, 2, w - cut - 9, h - 4}, k, k == "gpu.free" ? 19 : 17, color);
        } else if (k == "gpu.mem") {
            block(0, 0, w, h, plate);
            dial(w, h, name("显存 VRAM"), fg);
        } else if (k.startsWith("game.")) {
            block(0, 0, w, h, plate);
            if (k == "game.fps") {
                const double width = qMin(39., w * .25);
                text(8, 5, w - width - 22, h - 10, val(k), grid ? 48 : 65, fg, Qt::AlignHCenter, true);
                tag(w - width - 9, h * .51, width, h * .285, name("FPS"), yellow, black);
                hatch(w - width - 9, h * .19, width, h * .17, rule);
            } else {
                const bool low = k == "game.low";
                text(8, 1, w * .46, h - 2, name(low ? "1% LOW" : "帧时间"), 12, muted);
                if (low)
                    text(w * .56, 2, w * .44 - 8, h - 4, val(k), 20, fg, Qt::AlignRight, true);
                else
                    reading({w * .495, 2, w * .505 - 8, h - 4}, k, 18, fg);
                if (grid || !low)
                    block(8, 0, w - 16, 1, low ? ink : rule);
            }
            if (grid || k != "game.fps")
                block(0, 0, 1, h, rule);
        } else if (k == "gpu.used" && !hardware) {
            block(0, 0, w, h, black);
            text(8, 2, w * .116, h * .53, name("显存"), 13, white);
            text(w * .147, 2, w * .325, h * .53, capacity(true), 16, e.accent.isValid() ? e.accent : white);
            text(w * .492, 2, w * .157, h * .53, amount("gpu.mem"), 16, white, Qt::AlignHCenter);
            if (alert)
                block(w * .667, 5, w * .305, h * .42, yellow);
            text(w * .674, 3, w * .284, h * .51, (alert ? "仅余 " : "余 ") + amount("gpu.free"), 14,
                 alert ? black : white, Qt::AlignRight);
            bar(10, h * .63, w - 20, h * .2, 36, "gpu.mem", alert ? yellow : white, QColor("#505452"));
        } else if (k == "gpu.used" || k == "ram.used") {
            const QString ratio = gpu ? "gpu.mem" : "ram.load";
            block(0, 0, w, h, paper);
            block(0, 0, w, 1, gpu ? ink : rule);
            text(8, 1, w * .105, h - 2, name(gpu ? "显存" : "内存"), 13, ink);
            text(w * .142, 1, w * .345, h - 2, capacity(gpu), 16, fg);
            bar(w * .505, h * .345, w * .27, h * .31, 20, ratio, fg, track);
            if (gpu && alert)
                block(w * .808, h * .17, w * .165, h * .66, yellow);
            text(w * .807, 1, w * .155, h - 2, amount(ratio), 16, gpu && alert ? black : ink, Qt::AlignRight);
        } else if (grid) {
            const double upper = gpu ? h * .365 : 0;
            block(0, 0, w, h, paper);
            block(0, 0, w, 1, gpu ? ink : rule);
            const double y = upper + 2, hh = h - upper - 4;
            if (gpu) {
                if (k.endsWith(".load"))
                    hatch(10, upper * .38, 33, 6, muted);
                text(w * .41, 1, w * .59 - 9, upper - 1,
                     k.endsWith(".load")   ? "占用"
                     : k.endsWith(".temp") ? "温度"
                                           : "功耗",
                     11, muted, Qt::AlignRight);
            }
            double x = 5;
            if (k.endsWith(".load")) {
                tag(8, y + (hh - 17) / 2, w * .35, 17, name(gpu ? "GPU" : "CPU"), ink, paper);
                x = 10 + w * .35;
            } else if (!e.label.isEmpty()) {
                text(3, y, w * .38, hh, e.label, 11, muted);
                x = w * .43;
            }
            reading({x, y, w - x - 9, hh}, k, 19, fg);
        } else {
            block(0, 0, w, h, hardware ? plate : paper);
            if (base.box.x() == page.size().width() / 2)
                block(0, 0, 1, h, rule);
            if (k.endsWith(".load")) {
                const double pad = hardware ? 8 : 9;
                if (hardware)
                    tag(pad, (h - 17) / 2, 40, 17, name(gpu ? "GPU" : "CPU"), ink, paper);
                else
                    text(pad, 0, 40, h, name(gpu ? "GPU" : "CPU"), 14, ink);
                bar(52, h / 2 - 4, w - 105, 8, w < 140 ? 5 : 10, k, fg, track);
                text(w - 49, 1, 40, h - 2, amount(k), 16, fg, Qt::AlignRight);
            } else if (k.endsWith(".clock")) {
                block(9, 0, w - 18, 1, rule);
                text(9, 0, w * .31, h, name("频率"), 11, muted);
                text(w * .38, 0, w * .62 - 9, h, amount(k), 15, fg, Qt::AlignRight);
            } else {
                const bool temp = k.endsWith(".temp");
                const double labelH = e.label.isEmpty() ? 0 : h * .33;
                if (labelH)
                    text(3, 0, w - 6, labelH, e.label, 11, muted, Qt::AlignHCenter);
                reading({temp ? 5. : 1., labelH + 1, w - (temp ? 10. : 9.), h - labelH - 5}, k,
                        hardware ? (temp ? 42 : 16) : (temp ? 24 : 22), fg);
            }
        }
    }
};
} // namespace

bool paintGameCell(QPainter &p, const Page &page, const Piece &e, const Page &pattern, const Values &v,
                   const QDateTime &now) {
    if (e.slot < 0 || e.slot >= pattern.items.size())
        return false;
    const Piece &base = pattern.items.at(e.slot);
    // The final two template slots form the configurable footer in either orientation.
    const bool lower = e.slot >= pattern.items.size() - 2;
    if (base.style != e.style || (!lower && base.key != e.key))
        return false;
    p.save();
    p.translate(e.box.topLeft());
    p.setClipRect(QRect(QPoint(), e.box.size()), Qt::IntersectClip);
    Console{p, page, v, now}.cell(e, base, lower);
    p.restore();
    return true;
}
} // namespace dp
