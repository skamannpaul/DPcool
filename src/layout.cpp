#include "layout.h"
#include <QJsonArray>
#include <cmath>
#include <algorithm>
#include <QRegion>
namespace dp {
const QList<Metric> &catalog() {
    static const QList<Metric> metrics{{"cpu.temp", "CPU 温度", "°C", 100},
                                       {"gpu.temp", "GPU 温度", "°C", 100},
                                       {"cpu.load", "CPU 占用", "%", 100},
                                       {"gpu.load", "GPU 占用", "%", 100},
                                       {"ram.load", "内存占用", "%", 100},
                                       {"fan.pump", "水泵转速", "RPM", 4000},
                                       {"cpu.clock", "CPU 频率", "MHz", 6500},
                                       {"cpu.power", "CPU 功耗", "W", 300},
                                       {"gpu.clock", "GPU 频率", "MHz", 3500},
                                       {"gpu.power", "GPU 功耗", "W", 500},
                                       {"gpu.mem", "显存占用", "%", 100},
                                       {"gpu.used", "已用显存", "GB", 24, 1},
                                       {"ram.used", "已用内存", "GB", 64, 1},
                                       {"ram.free", "可用内存", "GB", 64, 1},
                                       {"ram.clock", "内存速率", "MT/s", 9000},
                                       {"fan.cpu", "CPU 风扇", "RPM", 3500},
                                       {"disk.temp", "硬盘温度", "°C", 90},
                                       {"gpu.fan", "显卡风扇", "%", 100},
                                       {"board.v12", "主板 12V", "V", 14, 2},
                                       {"board.v5", "主板 5V", "V", 6, 2},
                                       {"net.rx", "下载速度", "MB/s", 125, 1},
                                       {"net.tx", "上传速度", "MB/s", 125, 1},
                                       {"clock", "本地时间", "", 24},
                                       {"uptime", "运行时长", "h", 48, 1},
                                       {"pair.power", "CPU + GPU 功耗", "W", 800},
                                       {"gpu.total", "显存总量", "GB", 48, 1},
                                       {"gpu.free", "剩余显存", "GB", 48, 1},
                                       {"ram.total", "内存总量", "GB", 128, 1},
                                       {"game.fps", "游戏帧率", "FPS", 240},
                                       {"game.low", "1% Low", "FPS", 240},
                                       {"game.ms", "帧时间", "ms", 50, 1}};
    return metrics;
}
const Metric *findMetric(const QString &key) {
    for (const auto &m : catalog())
        if (m.key == key)
            return &m;
    return nullptr;
}
QString format(const Metric &m, const Values &v) {
    if (!v.contains(m.key))
        return QStringLiteral("—");
    // At whole-watt precision keep the large total consistent with its two displayed inputs.
    if (m.key == "pair.power" && v.contains("cpu.power") && v.contains("gpu.power"))
        return QString::number(qRound64(v["cpu.power"]) + qRound64(v["gpu.power"]));
    const double value = v.value(m.key);
    if (m.key == "clock") {
        int minutes = qRound(value * 60);
        return QString("%1:%2").arg(minutes / 60, 2, 10, QChar('0')).arg(minutes % 60, 2, 10, QChar('0'));
    }
    return QString::number(value, 'f', m.decimals);
}
void derivePower(Values &v) {
    v.remove("pair.power");
    if (v.contains("cpu.power") && v.contains("gpu.power") && v["cpu.power"] >= 0 && v["gpu.power"] >= 0)
        v["pair.power"] = v["cpu.power"] + v["gpu.power"];
}
bool powerKey(const QString &k) {
    return k == "cpu.power" || k == "gpu.power" || k == "pair.power";
}
PowerScale limitsFor(const QString &k) {
    if (k == "gpu.power")
        return {70, 180, 280, false};
    if (k == "pair.power")
        return {120, 300, 480, false};
    return {};
}
QColor powerColor(const PowerScale &scale, double w, bool paper) {
    if (w >= scale.peak)
        return QColor(paper ? "#ad1119" : "#ff6472");
    if (w >= scale.high)
        return QColor(paper ? "#b24808" : "#ffad4a");
    if (w >= scale.mid)
        return QColor(paper ? "#1947a8" : "#6da8ff");
    return QColor(paper ? "#00724f" : "#58dfbc");
}
Values example(int tick) {
    Values v;
    static const double sample[] = {56,   48,   32,   76,   58, 2680, 5200, 89,   2510, 165, 64,   7.7,
                                    18.5, 13.5, 6000, 1260, 37, 41,   12.1, 5.06, 8.6,  2.2, 14.5, 3.4};
    int i = 0;
    for (const auto &m : catalog()) {
        if (i >= int(std::size(sample)))
            break;
        const double val = sample[i];
        double amplitude = i < 2                ? 4.0
                           : (i == 2 || i == 3) ? 14.0
                           : i == 5             ? 42.0
                           : i == 7             ? 32.
                           : i == 9             ? 55.
                                                : 0;
        double delta =
            tick ? amplitude * (0.68 * std::sin(tick * .49 + i * 1.8) + 0.32 * std::sin(tick * 1.37 + i * .67))
                 : 0;
        v[m.key] = val + delta;
        ++i;
    }
    v["gpu.total"] = 12;
    v["gpu.used"] = 9.6 + 1.9 * std::sin(tick * .18);
    v["gpu.mem"] = 100 * v["gpu.used"] / v["gpu.total"];
    v["gpu.free"] = v["gpu.total"] - v["gpu.used"];
    v["ram.total"] = v["ram.used"] + v["ram.free"];
    v["game.fps"] = 144 + 22 * std::sin(tick * .43);
    v["game.low"] = 96 + 11 * std::sin(tick * .19);
    v["game.ms"] = 1000. / v["game.fps"];
    derivePower(v);
    return v;
}
QString Page::title() const {
    return name.isEmpty() ? themeNames().value(theme) : name;
}
QStringList themeNames() {
    return {"黑白排版", "紫色仪表",   "暗底大字",     "紫色仪表 · 8", "夜光双环", "冰蓝双栏",
            "橙黑功耗", "白底对照表", "黑白排版 · 8", "暗底大字 · 8", "红黑性能", "复古终端",
            "极简时钟", "功耗曲线",   "显存优先",     "帧率优先",     "硬件全览"};
}
QStringList styleNames() {
    return {"大号读数", "进度条", "数字与标签", "圆环仪表", "趋势图", "横向读数"};
}
QRect bounded(QRect r, QSize size) {
    int w = qBound(minW, r.width(), size.width()), h = qBound(minH, r.height(), size.height());
    return {qBound(0, r.x(), size.width() - w), qBound(0, r.y(), size.height() - h), w, h};
}
// The first three IDs are the v1 templates. New layouts keep each reading independently editable.
static Page expanded(int t, int rot) {
    Page p{t, rot, {}};
    const bool tall = p.size().width() == 240;
    const int W = p.size().width(), H = p.size().height();
    auto add = [&](QString key, int style, int x, int y, int w, int h) {
        Piece part{key, style, {x, y, w, h}, {}, {}};
        part.limits = limitsFor(key);
        part.limits.enabled = (t == PowerScope && powerKey(key));
        p.items << part;
    };
    const int half = W / 2;
    if (t == PowerScope) {
        const int split = tall ? 152 : 118;
        add("pair.power", Trend, 6, 6, W - 12, split - 9);
        add("cpu.power", Trend, 6, split + 3, half - 9, H - split - 9);
        add("gpu.power", Trend, half + 3, split + 3, half - 9, H - split - 9);
        return p;
    }
    const int end = H - (tall ? 57 : 47);
    if (t == ClockFace)
        add("clock", Headline, 6, 4, W - 12, tall ? 94 : 68);
    for (int k = 0; k < 2; k++) {
        const QString dev = k ? "gpu." : "cpu.";
        const auto temp = dev + "temp", load = dev + "load", power = dev + "power";
        const int x = k * half + 7, w = half - 14;
        if (t == VioletEight) {
            int row = end / 2, top = k * row + 5;
            int ring = tall ? 83 : 94, cell = (W - ring - 18) / 2;
            add(load, Gauge, 5, top, ring, row - 8);
            add(temp, Number, ring + 9, top, cell, row - 8);
            add(power, Number, ring + 13 + cell, top, cell, row - 8);
        } else if (t == Racing) {
            const int row = end / 2, top = k * row + 5, main = tall ? 96 : 127;
            add(load, Headline, 6, top, main, row - 9);
            add(temp, Inline, main + 12, top, W - main - 18, (row - 14) / 2);
            add(power, Meter, main + 12, top + (row - 14) / 2 + 4, W - main - 18, (row - 14) / 2);
        } else if (t == ClockFace) {
            const int top = tall ? 105 : 78, band = (end - top) / 3;
            add(temp, Inline, x, top, w, band - 3);
            add(load, Inline, x, top + band, w, band - 3);
            add(power, Inline, x, top + 2 * band, w, band - 3);
        } else if (t == Ledger || t == Terminal) {
            const int band = (end - 9) / 3;
            add(temp, Number, x, 6, w, band - 3);
            add(load, t == Terminal ? Meter : Number, x, 6 + band, w, band - 3);
            add(power, Number, x, 6 + 2 * band, w, band - 3);
        } else {
            const int cap = tall ? 127 : 94;
            const bool watt = t == Amber;
            const int upper = t == Glow ? cap + 12 : cap;
            int band = (end - upper - 10) / 2;
            add(watt ? power : temp, t == Glow ? Gauge : Headline, x, 6, w, upper);
            add(watt ? temp : load, (watt || t == Glow) ? Inline : Meter, x, upper + 9, w, band - 2);
            add(watt ? load : power, watt ? Meter : Inline, x, upper + 9 + band, w, band - 2);
        }
    }
    const int split = tall ? 98 : 136;
    add("ram.load", Inline, 5, end + 2, split - 7, H - end - 6);
    add("fan.pump", Inline, split + 3, end + 2, W - split - 8, H - end - 6);
    return p;
}
Page preset(int t, int rot) {
    if (gameTheme(t))
        return gamePreset(t, rot);
    if (t >= VioletEight)
        return expanded(t, rot);
    Page p{t, rot, {}};
    const bool portrait = p.size().width() == 240;
    auto add = [&](int idx, int style, int x, int y, int w, int h) {
        p.items.append(Piece{catalog()[idx].key, style, {x, y, w, h}, {}, {}});
    };
    for (int i = 0; i < 2; ++i) {
        if (t == Violet) {
            const int top = portrait ? 6 + 120 * i : 6 + 94 * i;
            const int ht = portrait ? 110 : 88;
            const int gauge = portrait ? 98 : 94;
            add(i, Gauge, 6, top, gauge, ht);
            add(i + 2, Meter, gauge + 12, top, p.size().width() - gauge - 18, ht);
        } else {
            int x = portrait ? 7 + 116 * i : 10 + 155 * i;
            int w = portrait ? 110 : 145;
            add(i, Headline, x, portrait ? 10 : 8, w, portrait ? 148 : (t == Paper ? 117 : 103));
            add(i + 2, Meter, x, portrait ? 164 : (t == Paper ? 129 : 116), w,
                portrait ? 67 : (t == Paper ? 38 : 49));
        }
    }
    if (portrait) {
        add(4, Number, 7, 239, 106, 74);
        add(5, Number, 119, 239, 114, 74);
    } else if (t == Violet) {
        add(4, Inline, 6, 194, 127, 40);
        add(5, Inline, 139, 194, 175, 40);
    } else {
        add(4, Number, 10, 173, 145, 60);
        add(5, Number, 165, 173, 145, 60);
    }
    return p;
}
ClockText GameClock::text(const QDateTime &local) const {
    const auto day = local.date();
    const auto time = local.time();
    ClockText result;
    if (date)
        result.date = day.toString(year ? "yyyy-MM-dd" : "MM-dd");
    if (weekday && day.isValid())
        result.weekday = QStringLiteral("周") + QStringLiteral("一二三四五六日").at(day.dayOfWeek() - 1);
    result.time = time.toString("HH:mm");
    if (seconds)
        result.seconds = time.toString(":ss");
    return result;
}
int GameClock::nextDelay(const QTime &now) const {
    return (seconds ? 1000 : (60 - now.second()) * 1000) - now.msec();
}
bool Page::hasGameClock() const {
    return gameTheme(theme) && std::any_of(items.cbegin(), items.cend(), [](const Piece &e) {
        return !e.hidden && e.isGameClock();
    });
}
bool Page::needsFrames() const {
    return std::any_of(items.cbegin(), items.cend(),
                       [](const Piece &e) { return !e.hidden && e.key.startsWith("game."); });
}
bool Page::hasVisibleItems() const {
    return std::any_of(items.cbegin(), items.cend(), [](const Piece &e) { return !e.hidden; });
}

bool Page::sameDisplay(const Page &other) const {
    if (theme != other.theme || rotation != other.rotation || name != other.name || night != other.night ||
        vramAlert != other.vramAlert || (clock != other.clock && hasGameClock()))
        return false;
    // Locking and edits to hidden widgets are local editor state.
    auto next = [](auto it, auto end) { return std::find_if(it, end, [](const Piece &e) { return !e.hidden; }); };
    auto a = next(items.cbegin(), items.cend());
    auto b = next(other.items.cbegin(), other.items.cend());
    while (a != items.cend() && b != other.items.cend()) {
        auto piece = *a;
        piece.locked = b->locked;
        if (piece != *b)
            return false;
        a = next(++a, items.cend());
        b = next(++b, other.items.cend());
    }
    return a == items.cend() && b == other.items.cend();
}

bool Page::arrange() {
    // Try different row counts. Each row is split around the fixed widgets,
    // then space is shared evenly across the widest remaining spans.
    constexpr int gap = 4;
    QList<int> movable;
    QRegion occupied;
    for (int i = 0; i < items.size(); ++i) {
        const auto &e = items.at(i);
        if (e.hidden)
            continue;
        if (e.locked)
            occupied += e.box.adjusted(-gap, -gap, gap, gap);
        else
            movable << i;
    }
    if (movable.isEmpty())
        return false;
    struct Span {
        QRect rect;
        int count = 0;
        int nextWidth() const { return (rect.width() + gap) / (count + 1) - gap; }
    };
    const auto area = size();
    double bestScore = 0;
    QList<QRect> best;
    for (int rows = 1; rows <= (area.height() - gap) / (minH + gap); ++rows) {
        QList<Span> spans;
        for (int row = 0; row < rows; ++row) {
            const int y = gap + row * (area.height() - gap) / rows;
            const int bottom = (row + 1) * (area.height() - gap) / rows;
            // Project obstacles onto a single horizontal line to keep full-height slots.
            QRegion free(QRect(gap, y, area.width() - 2 * gap, 1));
            for (const auto &box : occupied) {
                if (box.bottom() >= y && box.top() < bottom)
                    free -= QRect(box.x(), y, box.width(), 1);
            }
            for (const auto &r : free)
                if (r.width() >= minW)
                    spans.append(Span{QRect(r.x(), y, r.width(), bottom - y)});
        }
        for (int i = 0; i < movable.size(); ++i) {
            auto widest = std::max_element(spans.begin(), spans.end(), [](const Span &a, const Span &b) {
                return a.nextWidth() < b.nextWidth();
            });
            if (widest == spans.end() || widest->nextWidth() < minW)
                break;
            ++widest->count;
        }
        QList<QRect> boxes;
        double score = 0;
        for (const auto &span : spans) {
            for (int c = 0; c < span.count; ++c) {
                const int width = span.rect.width() + gap;
                const int left = c * width / span.count;
                const int w = (c + 1) * width / span.count - left - gap;
                const int h = span.rect.height();
                const int style = items.at(movable.at(boxes.size())).style;
                const double aspect = style == Gauge ? 1.05 : style == Inline ? 3.0 : 1.9;
                score += std::sqrt(double(w) * h) / (1 + 0.32 * std::abs(std::log(w / (h * aspect))));
                boxes << QRect(span.rect.x() + left, span.rect.y(), w, h);
            }
        }
        if (boxes.size() == movable.size() && score > bestScore) {
            bestScore = score;
            best = boxes;
        }
    }
    if (best.isEmpty())
        return false;
    for (int i = 0; i < movable.size(); ++i)
        items[movable.at(i)].box = best.at(i);
    return true;
}

QJsonObject Page::json() const {
    QJsonArray list;
    for (const auto &e : items)
        list.append(QJsonObject{{"metric", e.key},
                                {"style", e.style},
                                {"slot", e.slot},
                                {"x", e.box.x()},
                                {"y", e.box.y()},
                                {"w", e.box.width()},
                                {"h", e.box.height()},
                                {"color", e.accent.isValid() ? e.accent.name() : QString()},
                                {"label", e.label},
                                {"hidden", e.hidden},
                                {"locked", e.locked},
                                {"tint", e.limits.enabled},
                                {"mid", e.limits.mid},
                                {"high", e.limits.high},
                                {"peak", e.limits.peak}});
    QJsonObject page{{"name", name},  {"theme", theme}, {"rotation", rotation},
                     {"items", list}, {"night", night}, {"vramAlert", vramAlert}};
    if (gameTheme(theme))
        page["gameClock"] = QJsonObject{{"date", clock.date}, {"weekday", clock.weekday},
                                        {"seconds", clock.seconds}, {"year", clock.year}};
    return page;
}
std::optional<Page> Page::load(const QJsonObject &o) {
    Page p{o["theme"].toInt(-1), o["rotation"].toInt(-1), {}};
    if (p.theme < 0 || p.theme >= ThemeCount || p.rotation < 0 || p.rotation > 270 || p.rotation % 90 ||
        !o["items"].isArray())
        return {};
    if (gameTheme(p.theme)) {
        p.night = o["night"].toBool(p.theme == GameFps);
        p.vramAlert = o["vramAlert"].toInt(90);
        if (p.vramAlert < 50 || p.vramAlert > 100)
            return {};
        if (o.contains("gameClock")) {
            if (!o["gameClock"].isObject())
                return {};
            const auto c = o["gameClock"].toObject();
            for (const auto *key : {"date", "weekday", "seconds", "year"})
                if (c.contains(key) && !c[key].isBool())
                    return {};
            p.clock = {c["date"].toBool(), c["weekday"].toBool(), c["seconds"].toBool(), c["year"].toBool()};
        }
    }
    p.name = o["name"].toString().simplified().left(24);
    const QJsonArray a = o["items"].toArray();
    if (a.size() > maxPieces)
        return {};
    for (const auto &value : a) {
        const auto j = value.toObject();
        const int x = j["x"].toInt(-1), y = j["y"].toInt(-1), w = j["w"].toInt(-1), h = j["h"].toInt(-1);
        const auto key = j["metric"].toString(), color = j["color"].toString();
        int style = j["style"].toInt(-1);
        if (!findMetric(key) || style < 0 || style >= StyleCount || x < 0 || y < 0 || w < minW || h < minH ||
            x > p.size().width() || y > p.size().height() || w > p.size().width() - x ||
            h > p.size().height() - y || (!color.isEmpty() && !QColor::isValidColorName(color)))
            return {};
        p.items.append(Piece{key, style, QRect(x, y, w, h), color.isEmpty() ? QColor() : QColor(color),
                             j["label"].toString().left(20)});
        const int slot = j["slot"].toInt(-1);
        if (slot < -1 || slot >= maxPieces || (slot >= 0 && !gameTheme(p.theme)))
            return {};
        p.items.last().slot = slot;
        p.items.last().hidden = j["hidden"].toBool();
        p.items.last().locked = j["locked"].toBool();
        auto scale = limitsFor(key);
        scale.mid = j["mid"].toInt(scale.mid);
        scale.high = j["high"].toInt(scale.high);
        scale.peak = j["peak"].toInt(scale.peak);
        scale.enabled = powerKey(key) && j["tint"].toBool(false);
        p.items.last().limits = scale.valid() ? scale : limitsFor(key);
    }
    return p;
}
} // namespace dp
