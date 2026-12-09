#pragma once
#include <QJsonObject>
#include <QRect>
#include <QColor>
#include <QHash>
#include <QList>
#include <optional>

namespace dp {
struct Metric {
    QString key, name, unit;
    double full;
    int decimals = 0;
};
const QList<Metric> &catalog();
const Metric *findMetric(const QString &key);
using Values = QHash<QString, double>;
using History = QHash<QString, QList<double>>;
Values example(int tick);
void derivePower(Values &values);
bool powerKey(const QString &key);
struct PowerScale {
    int mid = 50, high = 120, peak = 200;
    bool enabled = false;
    bool operator==(const PowerScale &) const = default;
    bool valid() const { return mid > 0 && mid < high && high < peak && peak <= 9999; }
};
PowerScale limitsFor(const QString &key);
QColor powerColor(const PowerScale &scale, double watts, bool paper);
QString format(const Metric &m, const Values &v);
enum Style { Headline, Meter, Number, Gauge, Trend, Inline, StyleCount };
enum Theme {
    Paper,
    Violet,
    Night,
    VioletEight,
    Glow,
    Ice,
    Amber,
    Ledger,
    PaperEight,
    NightEight,
    Racing,
    Terminal,
    ClockFace,
    PowerScope,
    GameVram,
    GameFps,
    GameHardware,
    ThemeCount
};
constexpr bool gameTheme(int t) {
    return t >= GameVram && t < ThemeCount;
}
struct Piece {
    QString key;
    int style = Number;
    QRect box;
    QColor accent;
    QString label;
    PowerScale limits;
    bool hidden = false, locked = false;
    int slot = -1; // Stable template identity independent of layer order and position.
    bool operator==(const Piece &) const = default;
};
struct Page {
    int theme = Violet;
    int rotation = 0;
    QList<Piece> items;
    QString name;
    bool night = false;
    int vramAlert = 90;
    QString title() const;
    bool needsFrames() const;
    QSize size() const { return rotation % 180 == 0 ? QSize(320, 240) : QSize(240, 320); }
    bool operator==(const Page &) const = default;
    bool hasVisibleItems() const;
    bool sameDisplay(const Page &other) const;
    bool arrange();
    QJsonObject json() const;
    static std::optional<Page> load(const QJsonObject &);
};
constexpr int minW = 36, minH = 18, maxPieces = 32;
QRect bounded(QRect rect, QSize area);
Page preset(int theme, int rotation = 0);
Page gamePreset(int theme, int rotation);
QStringList themeNames();
QStringList styleNames();
} // namespace dp
