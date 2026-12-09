#include "render.h"
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <algorithm>

namespace dp {
namespace {
struct Face {
    QPainter &p;
    bool terminal = false;
    // Fit both the text and its baseline to a box in physical LCD pixels.
    void text(QRectF area, const QString &s, double pixel, QColor c, bool bold = true,
              Qt::Alignment align = Qt::AlignLeft, bool numeric = false) const {
        if (s.isEmpty() || area.width() < 2 || area.height() < 2)
            return;
        QFont f(terminal ? "Consolas" : numeric ? "Arial" : "Microsoft YaHei UI");
        f.setWeight(bold ? QFont::Bold : QFont::Normal);
        f.setHintingPreference(QFont::PreferNoHinting);
        f.setPixelSize(qMax(5, qRound(pixel)));
        QFontMetricsF metrics(f);
        auto bounds = metrics.tightBoundingRect(s);
        if (bounds.isEmpty())
            return;
        const double scale = qMin(1., qMin(area.width() / bounds.width(), area.height() / bounds.height()));
        double left = area.left();
        if (align & Qt::AlignRight)
            left = area.right() - bounds.width() * scale;
        if (align & Qt::AlignHCenter)
            left = area.center().x() - bounds.width() * scale / 2;
        p.save();
        p.setFont(f);
        p.setPen(c);
        p.translate(left, area.center().y() - bounds.height() * scale / 2);
        p.scale(scale, scale);
        p.drawText(QPointF(-bounds.x(), -bounds.y()), s);
        p.restore();
    }
    void reading(QRectF a, const QString &val, const QString &unit, QColor fg, QColor accent, bool high) const {
        const double small = qMin(a.height() * (high ? .46 : .59), a.width() * .18);
        const double uw = unit.isEmpty() ? 0 : qMin(a.width() * .32, small * (unit.length() * .64 + .12));
        const double main = qMin(a.height() * 1.27, (a.width() - uw - 3) / (qMax(1, int(val.size())) * .55));
        QFont f("Arial");
        f.setBold(true);
        f.setPixelSize(qMax(5, qRound(main)));
        double w = qMin(a.width() - uw - 2, QFontMetricsF(f).tightBoundingRect(val).width());
        text({a.x(), a.y(), w, a.height()}, val, main, fg, true, Qt::AlignLeft, true);
        text({a.x() + w + 3, a.y() + a.height() * (high ? .08 : .49), uw, a.height() * .49}, unit, small, accent,
             true, Qt::AlignLeft, true);
    }
    void graph(QRectF a, const QList<double> &vals, QColor c) const {
        if (vals.size() < 2 || a.height() < 3 || a.width() < 5)
            return;
        const auto mm = std::minmax_element(vals.cbegin(), vals.cend());
        const double range = qMax(1., *mm.second - *mm.first);
        QPainterPath path;
        for (qsizetype i = 0; i < vals.size(); ++i) {
            QPointF pt(a.left() + a.width() * i / (vals.size() - 1),
                       a.center().y() - a.height() * (vals[i] - (*mm.second + *mm.first) / 2) / range);
            if (i == 0)
                path.moveTo(pt);
            else
                path.lineTo(pt);
        }
        p.save();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(c, 1.25));
        p.drawPath(path);
        path.lineTo(a.bottomRight());
        path.lineTo(a.bottomLeft());
        path.closeSubpath();
        QLinearGradient fade(a.topLeft(), a.bottomLeft());
        c.setAlpha(110);
        fade.setColorAt(0, c);
        c.setAlpha(5);
        fade.setColorAt(1, c);
        p.fillPath(path, fade);
        p.restore();
    }
};

struct Palette {
    const char *bg, *surface, *cpu, *gpu, *fg, *muted, *line;
};
Palette colors(int theme) {
    switch (theme) {
    case VioletEight:
        return {"#0b0b11", "#1c1b24", "#cf81ff", "#9989ff", "#f9f8ff", "#d2d0df", "#3b394b"};
    case Ice:
        return {"#07131c", "#112532", "#5de5df", "#78b7ff", "#ffffff", "#c8dce4", "#27424f"};
    case Glow:
        return {"#0a1010", "#17211f", "#8befbe", "#f1ce74", "#fcfffc", "#c9d8ce", "#2a3b37"};
    case Amber:
        return {"#101012", "#1e1d1d", "#ffa143", "#ffa143", "#ffffff", "#ede7df", "#443c35"};
    case Ledger:
        return {"#f8f8f5", "#e6ebf1", "#154fc6", "#154fc6", "#12141a", "#333943", "#1b1d24"};
    case PaperEight:
        return {"#fffefa", "#edede8", "#131313", "#131313", "#101010", "#242424", "#101010"};
    case Racing:
        return {"#0e0b0c", "#21171c", "#ff4a4a", "#ff717c", "#fffafa", "#e9d9dd", "#4a3038"};
    case Terminal:
        return {"#04100b", "#0a2519", "#72fda5", "#72fda5", "#bafed0", "#80d999", "#245b38"};
    case NightEight:
        return {"#09090c", "#17171f", "#d598ff", "#aaa0ff", "#fffdff", "#e0deed", "#353342"};
    case ClockFace:
        return {"#10111c", "#202235", "#fdd291", "#adc8ff", "#f5f3ff", "#c0c3d7", "#363951"};
    case PowerScope:
        return {"#0a1018", "#161f2c", "#71ddf1", "#bc9dff", "#f5f8ff", "#cad4e2", "#39485b"};
    default:
        return {"#101016", "#16171e", "#ffc571", "#a6abff", "#ffffff", "#dedeea", "#383840"};
    }
}
void paintExpanded(QPainter &p, const Piece &e, int theme, const Values &values, const History &hist,
                   const Metric &m, bool grouped) {
    const auto pal = colors(theme);
    const bool white = theme == PaperEight || theme == Ledger;
    const bool gpu = e.key.startsWith("gpu.");
    const bool bottom = e.key == "ram.load" || e.key == "fan.pump";
    const bool power = powerKey(e.key);
    const bool tint = power && e.limits.enabled && values.contains(e.key);
    const bool total = e.key == "pair.power";
    const double w = e.box.width(), h = e.box.height();
    const double v = values.value(e.key), fraction = qBound(0., v / m.full, 1.);
    const QString val = format(m, values), unit = values.contains(e.key) ? m.unit : QString();
    const QColor fg(pal.fg), muted(pal.muted), line(pal.line);
    const QColor base = e.accent.isValid() ? e.accent : QColor(gpu ? pal.gpu : pal.cpu);
    const QColor a = tint ? powerColor(e.limits, v, white) : base;
    QString label = e.label.isEmpty() ? m.name : e.label;
    if (e.label.isEmpty()) {
        if ((theme == ClockFace || theme == Terminal) && w < 120 && e.style != Headline && !bottom)
            label = label.replace(" ", "");
        if (e.key == "ram.load")
            label = "内存";
        if (e.key == "fan.pump")
            label = "水泵";
        if (grouped && (e.style == Inline || e.style == Meter || theme == VioletEight) && !bottom &&
            (theme == VioletEight || theme == Glow || theme == Ice || theme == Amber || theme == PaperEight ||
             theme == NightEight || theme == Racing) &&
            (e.key.endsWith(".power") || e.key.endsWith(".load") || e.key.endsWith(".temp")) && !total) {
            if (e.style == Gauge)
                label = gpu ? "GPU" : "CPU";
            else if (e.style != Headline)
                label = label.section(' ', 1);
        }
        if (e.style == Gauge && (theme == Glow || theme == VioletEight) &&
            (e.key.endsWith(".load") || e.key.endsWith(".temp")))
            label = gpu ? "GPU" : "CPU";
        if (total)
            label = "CPU + GPU";
    }
    p.save();
    p.translate(e.box.topLeft());
    p.setClipRect(QRectF(0, 0, w, h));
    p.setPen(Qt::NoPen);
    Face f{p, theme == Terminal};
    auto block = [&](QColor color, int radius = 0) {
        p.setBrush(color);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(0, 0, w, h), radius, radius);
    };
    auto rule = [&](double y, QColor c, double thickness = 1.) { p.fillRect(QRectF(0, y, w, thickness), c); };
    const double pad = qMin(8., w * .055);
    if (theme == VioletEight || theme == PowerScope) {
        p.setPen(QPen(line, 1));
        p.setBrush(QColor(pal.surface));
        p.drawRoundedRect(QRectF(.5, .5, w - 1, h - 1), 6, 6);
    } else if (bottom && !white)
        block(QColor(pal.surface), 3);
    else if (theme == Terminal || theme == Racing)
        block(QColor(pal.surface), 2);
    auto pair = [&](double top, double ph) {
        const bool longLabel = label.length() > 3;
        double share = longLabel ? .51 : (unit == "RPM" ? .31 : .40);
        const double space = w - pad * 2;
        f.text({pad, top, space * share - 2, ph}, label, qMin(17., ph * .62), muted, white);
        auto right = QRectF(pad + space * share, top, space * (1 - share), ph);
        QString number = val + (unit == "RPM" ? " " : "") + unit;
        f.text(right, number, qMin(power ? 28. : 24., ph * .84), power || e.accent.isValid() ? a : fg, true,
               Qt::AlignRight, true);
    };
    switch (e.style) {
    case Gauge: {
        const double d = qMin(w, h) * .78;
        QRectF arc((w - d) / 2, (h - d) / 2, d, d);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(line, d * .098));
        p.drawEllipse(arc);
        QLinearGradient gradient(arc.topRight(), arc.bottomLeft());
        gradient.setColorAt(0, a);
        gradient.setColorAt(1, a.darker(145));
        p.setPen(QPen(gradient, d * .098, Qt::SolidLine, Qt::RoundCap));
        if (fraction > 0)
            p.drawArc(arc, 90 * 16, -qRound(360 * 16 * fraction));
        bool above = theme == Glow;
        f.text({arc.x() + d * .11, arc.y() + d * (above ? .22 : .615), d * .78, d * .18}, label, d * .19, a, true,
               Qt::AlignCenter);
        f.text({arc.x() + d * .09, arc.y() + d * (above ? .455 : .225), d * .82, d * .32}, val + unit, d * .42, fg,
               true, Qt::AlignCenter, true);
        break;
    }
    case Headline: {
        const bool clock = e.key == "clock";
        const bool invert = theme == Amber || theme == Racing;
        const QColor ink = invert ? QColor("#121015") : fg;
        if (clock) {
            f.text({pad, 1, w - 2 * pad, h - 4}, val, h * 1.08, a, true, Qt::AlignCenter, true);
            rule(h - 1, line);
            break;
        }
        if (invert)
            block(a, 4);
        else if (white)
            rule(0, base, 4);
        else
            p.fillRect(QRectF(pad, 7, 4, h * .17), a);
        f.text({pad + (white || invert ? 0 : 10), 4, w - 2 * pad - 10, h * .24}, label, qMin(20., h * .2),
               invert || white ? ink : a);
        if (white)
            rule(qRound(h * .31), line);
        f.reading({pad, h * .36, w - 2 * pad, h * .545}, val, unit, ink, invert || white ? ink : a, true);
        break;
    }
    case Inline:
    case Meter: {
        const bool bar = e.style == Meter;
        if ((white || theme == NightEight || theme == ClockFace) && !bottom)
            rule(0, line);
        if (white && bottom)
            rule(0, line, 3);
        if (theme == Terminal)
            rule(0, line);
        pair(h * (bar ? .025 : .08), h * (bar ? .67 : .84));
        if (bar) {
            const double bw = w - 2 * pad, barH = qMax(2., h * .14);
            p.fillRect(QRectF(pad, .78 * h, bw, barH), line.lighter(white ? 640 : 100));
            p.fillRect(QRectF(pad, .78 * h, bw * fraction, barH), a);
            if (theme == NightEight || theme == Terminal || theme == Amber || theme == Racing)
                for (int k = 1; k < 18; ++k)
                    p.fillRect(QRectF(qRound(pad + k * bw / 18.), .78 * h, 1, barH), QColor(pal.bg));
        }
        break;
    }
    case Number: {
        const bool banner = theme == Ledger && power;
        if (banner)
            block(a, 2);
        else if (white || theme == Terminal)
            rule(0, line, white ? 2 : 1);
        const QColor ink = banner ? (a.lightnessF() < .55 ? QColor(Qt::white) : QColor("#0e1120")) : fg;
        const bool center = theme == VioletEight;
        f.text({pad, h * .065, w - 2 * pad, h * .30}, label, qMin(17., h * .25), banner ? ink : muted,
               white || theme == Terminal, center ? Qt::AlignCenter : Qt::AlignLeft);
        f.text({pad, h * .405, w - 2 * pad, h * .48}, val + unit, qMin(36., h * .56),
               banner                        ? ink
               : power || e.accent.isValid() ? a
                                             : fg,
               true, center ? Qt::AlignCenter : Qt::AlignLeft, true);
        break;
    }
    case Trend: {
        const bool wide = w > 192;
        const int labelSize = wide ? 17 : 14;
        f.text({pad, h * .05, w - 2 * pad, h * .18}, label, labelSize, muted);
        f.text({pad, h * .255, w - 2 * pad, h * .32}, val + (unit.isEmpty() ? "" : " ") + unit, wide ? 48 : 32, a,
               true, Qt::AlignLeft, true);
        if (wide && h > 85)
            f.text({w - 80, h * .05, 70, h * .18}, QString::number(hist.value(e.key).size()) + " s", 14, muted,
                   false, Qt::AlignRight, true);
        if (hist.value(e.key).size() > 1)
            f.graph({pad, h * .66, w - pad * 2, h * .265}, hist.value(e.key), a);
        else
            p.fillRect(QRectF(pad, h * .84, w - 2 * pad, 1), line);
        break;
    }
    }
    p.restore();
}

void paintPiece(QPainter &p, const Piece &e, int theme, const Values &v, const History &history, bool grouped) {
    const Metric *m = findMetric(e.key);
    if (!m)
        return;
    if (theme >= VioletEight) {
        paintExpanded(p, e, theme, v, history, *m, grouped);
        return;
    }
    const bool white = theme == Paper, violet = theme == Violet;
    const bool secondary = e.key.startsWith("gpu") || e.key.startsWith("fan.");
    const QColor fg = white ? QColor("#101013") : QColor("#faf9ff");
    const QColor muted = white ? fg : QColor("#e0dfe9");
    const QColor accent = powerKey(e.key) && e.limits.enabled && v.contains(e.key)
                              ? powerColor(e.limits, v.value(e.key), white)
                          : e.accent.isValid() ? e.accent
                          : white              ? fg
                                               : QColor(secondary ? "#9788ff" : "#d086ff");
    const QColor line = white ? QColor("#242329") : QColor("#373741");
    const QColor track = white ? QColor("#dadadd") : QColor(violet ? "#09090f" : "#2b2b36");
    const double w = e.box.width(), h = e.box.height();
    QString title = e.label.isEmpty() ? m->name : e.label;
    if (e.style == Inline && e.label.isEmpty()) {
        if (e.key == "ram.load")
            title = "内存";
        if (e.key == "fan.pump")
            title = "水泵";
    }
    const QString val = format(*m, v), unit = v.contains(e.key) ? m->unit : QString();
    const double fraction = qBound(0., v.value(e.key) / m->full, 1.);
    p.save();
    p.translate(e.box.topLeft());
    p.setClipRect(QRectF(0, 0, w, h));
    Face f{p};
    if (violet) {
        p.setPen(QPen(QColor("#3c3b46"), 1));
        p.setBrush(QColor("#1d1c24"));
        p.drawRoundedRect(QRectF(.5, .5, w - 1, h - 1), 6, 6);
    }
    const double margin = violet ? qMin(9., w * .06) : 2;
    const double avail = w - margin * 2;
    auto labelPair = [&](double rowY, double rowH) {
        const double ratio = val.length() + unit.length() > 5 ? .43 : .54;
        f.text({margin, rowY, avail * ratio - 2, rowH}, title, qMin(18., rowH * .71), muted, white);
        f.text({margin + avail * ratio, rowY, avail * (1. - ratio), rowH}, val + (unit == "RPM" ? " " : "") + unit,
               qMin(25., rowH * .85), powerKey(e.key) && e.limits.enabled ? accent : fg, true, Qt::AlignRight,
               true);
    };
    switch (e.style) {
    case Headline: {
        if (white) {
            p.fillRect(QRectF(0, 0, w, 4), accent);
            p.fillRect(QRectF(0, h * .315, w, 1.5), line);
        } else
            p.fillRect(QRectF(margin, h * .069, 4, h * .165), accent);
        const double off = white ? 0. : 10.;
        f.text({margin + off, h * (white ? .055 : .02), avail - off, h * .26}, title, h * .174, fg);
        f.reading({margin, h * (white ? .36 : .30), avail, h * (white ? .43 : .64)}, val, unit, fg, accent, true);
        if (white)
            f.graph({margin, h * .845, avail, h * .13}, history.value(e.key), accent);
        break;
    }
    case Meter: {
        if (!violet)
            p.fillRect(QRectF(0, 0, w, 1), line);
        const bool tall = h > 60;
        labelPair(h * (tall ? .07 : .045), h * (tall ? .34 : .66));
        if (tall)
            f.graph({margin, h * .47, avail, h * .22}, history.value(e.key), accent);
        const double bh = qMax(2., h * (tall ? .105 : .16));
        QRectF bar(margin, h * (tall ? .795 : .77), avail, bh);
        p.fillRect(bar, track);
        bar.setWidth(qRound(avail * fraction));
        p.fillRect(bar, accent);
        if (theme == Night)
            for (int i = 1; i < 20; ++i)
                p.fillRect(QRectF(qRound(margin + i * avail / 20.), bar.top(), 1, bh), QColor("#09090c"));
        break;
    }
    case Number: {
        if (!violet)
            p.fillRect(QRectF(0, 0, w, white ? 4 : 1), white ? fg : line);
        if (white) {
            const double tw = qMin(avail, 8 + title.size() * h * .24);
            p.fillRect(QRectF(margin, h * .15, tw, h * .32), fg);
            f.text({margin + 2, h * .15, tw - 4, h * .32}, title, h * .22, Qt::white, true, Qt::AlignCenter);
        } else
            f.text({margin, h * .075, avail, h * .34}, title, h * .27, muted, false);
        f.reading({margin, h * .52, avail, h * .42}, val, unit, fg, accent, false);
        break;
    }
    case Gauge: {
        const double d = qMin(w, h) * .83;
        QRectF arc((w - d) / 2, (h - d) / 2, d, d);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(white ? track : QColor("#37363f"), d * .102));
        p.drawEllipse(arc);
        QLinearGradient grad(arc.bottomLeft(), arc.topRight());
        grad.setColorAt(0, accent.darker(175));
        grad.setColorAt(1, accent);
        p.setPen(QPen(grad, d * .102, Qt::SolidLine, Qt::RoundCap));
        if (fraction > 0)
            p.drawArc(arc, 90 * 16, -qRound(360 * 16 * fraction));
        f.text({arc.x() + d * .13, arc.y() + d * .21, d * .74, d * .34}, val + unit, d * .39, fg, true,
               Qt::AlignCenter, true);
        f.text({arc.x() + d * .15, arc.y() + d * .59, d * .7, d * .19}, title, d * .165, muted, true,
               Qt::AlignCenter);
        break;
    }
    case Trend:
        labelPair(h * .04, h * .42);
        f.graph({margin, h * .55, avail, h * .38}, history.value(e.key), accent);
        break;
    case Inline:
        labelPair(h * .09, h * .82);
        break;
    }
    p.restore();
}
// Short labels such as “温度” are only unambiguous in the original CPU/GPU groups.
bool usesPresetGroups(const Page &page) {
    if (page.theme < VioletEight || page.theme == PowerScope || page.theme == ClockFace)
        return false;
    const auto original = preset(page.theme, page.rotation);
    if (std::count_if(page.items.cbegin(), page.items.cend(), [](const Piece &e) { return !e.hidden; }) !=
        original.items.size())
        return false;
    return std::all_of(original.items.cbegin(), original.items.cend(), [&](const Piece &slot) {
        return std::any_of(page.items.cbegin(), page.items.cend(), [&](const Piece &e) {
            return !e.hidden && e.key == slot.key && e.box == slot.box && e.style == slot.style;
        });
    });
}
} // namespace
void drawPage(QPainter &p, const Page &page, const Values &v, const History &history, const QDateTime &now) {
    if (gameTheme(page.theme)) {
        const auto pattern = gamePreset(page.theme, page.rotation);
        p.fillRect(QRect(QPoint(), page.size()), QColor(page.night ? "#191b1b" : "#f4f4f0"));
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        for (const auto &e : page.items)
            if (!e.hidden && !paintGameCell(p, page, e, pattern, v, now))
                paintPiece(p, e, page.night ? NightEight : PaperEight, v, history, false);
        return;
    }
    p.fillRect(QRect(QPoint(), page.size()), QColor(page.theme >= VioletEight ? colors(page.theme).bg
                                                    : page.theme == Paper     ? "#fcfcfa"
                                                    : page.theme == Violet    ? "#0d0d12"
                                                                              : "#08080b"));
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const bool grouped = usesPresetGroups(page);
    for (const auto &e : page.items)
        if (!e.hidden)
            paintPiece(p, e, page.theme, v, history, grouped);
}
QImage render(const Page &page, const Values &v, const History &history, const QDateTime &now) {
    QImage img(page.size(), QImage::Format_RGB32);
    QPainter p(&img);
    drawPage(p, page, v, history, now);
    p.end();
    return img.convertToFormat(QImage::Format_RGB16, Qt::AvoidDither);
}
QImage toPanel(const QImage &image, int rotation) {
    QImage out = image;
    if (rotation)
        out = image.transformed(QTransform().rotate(rotation), Qt::FastTransformation);
    if (out.size() != QSize(320, 240))
        return {};
    return out.convertToFormat(QImage::Format_RGB16, Qt::AvoidDither);
}
QImage logo(int side) {
    QImage icon(side, side, QImage::Format_ARGB32_Premultiplied);
    icon.fill(Qt::transparent);
    QPainter p(&icon);
    p.scale(side / 64., side / 64.);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    QLinearGradient g(0, 0, 64, 64);
    g.setColorAt(0, QColor("#c2adff"));
    g.setColorAt(1, QColor("#754cee"));
    p.setBrush(g);
    p.drawRoundedRect(QRectF(0, 0, 64, 64), 16, 16);
    p.setBrush(QColor("#150f2a"));
    p.translate(32, 32);
    for (int i = 0; i < 5; i++) {
        QPainterPath blade;
        blade.moveTo(-4, -7);
        blade.cubicTo(-8, -17, -4, -25, 9, -22);
        blade.cubicTo(3, -17, 13, -14, 5, -7);
        blade.closeSubpath();
        p.drawPath(blade);
        p.rotate(72);
    }
    p.drawEllipse(QPointF(0, 0), 5, 5);
    return icon;
}
} // namespace dp
