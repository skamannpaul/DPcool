#include <QtTest>
#include <QTemporaryDir>
#include <QQuickWindow>
#include "canvas.h"
#include "frames.h"
#include "monitor.h"
#include <windows.h>
#include "render.h"
using namespace dp;

class Checks : public QObject {
    Q_OBJECT
  private slots:
    void templatesAndOrientation() {
        History h;
        for (int i = 0; i < 30; i++) {
            auto frame = example(i);
            for (auto k = frame.cbegin(); k != frame.cend(); ++k)
                h[k.key()] << k.value();
        }
        for (int t = 0; t < ThemeCount; ++t)
            for (int rot : {0, 90, 180, 270}) {
                auto p = preset(t, rot);
                QCOMPARE(p.items.size(), t < 3               ? 6
                                         : t == PowerScope   ? 3
                                         : t == ClockFace    ? 9
                                         : t == GameHardware ? 15
                                         : gameTheme(t)      ? 13
                                                             : 8);
                if (t >= VioletEight) {
                    QSet<QString> keys;
                    for (auto &piece : p.items)
                        keys.insert(piece.key);
                    QVERIFY(keys.contains("cpu.power") && keys.contains("gpu.power"));
                    if (gameTheme(t)) {
                        for (const auto &key : {"cpu.temp", "gpu.temp", "cpu.load", "gpu.load", "ram.used"})
                            QVERIFY(keys.contains(key));
                        QVERIFY(keys.contains("gpu.used") || keys.contains("gpu.mem"));
                        for (const auto &key : {"game.fps", "game.low", "game.ms"})
                            QCOMPARE(keys.contains(key), t != GameHardware);
                    } else if (t != PowerScope) {
                        for (const auto &key :
                             {"cpu.temp", "gpu.temp", "cpu.load", "gpu.load", "ram.load", "fan.pump"})
                            QVERIFY(keys.contains(key));
                    }
                }
                auto loaded = Page::load(p.json());
                QVERIFY(loaded && *loaded == p);
                for (int i = 0; i < p.items.size(); ++i) {
                    const auto b = p.items[i].box;
                    QVERIFY(QRect(QPoint(), p.size()).contains(b));
                    for (int j = 0; j < i; ++j)
                        QVERIFY(!p.items[j].box.intersects(b));
                }
                auto img = render(p, example(0), h);
                QCOMPARE(img.size(), p.size());
                QCOMPARE(img.format(), QImage::Format_RGB16);
                auto fb = toPanel(img, rot);
                QCOMPARE(fb.size(), QSize(320, 240));
                QCOMPARE(Device::pixels(fb).size(), 153600);
                QVERIFY(img != render(p, {}, {}));
            }
    }
    void packetsAndPixelOrder() {
        QCOMPARE(Device::packet(QByteArray::fromHex("09")).toHex(), QByteArray("aa0100092991"));
        QCOMPARE(Device::packet(QByteArray::fromHex("06036100")).toHex(), QByteArray("aa040006036100d246"));
        QCOMPARE(Device::packet(QByteArray::fromHex("0001005802002c01")).toHex(),
                 QByteArray("aa08000001005802002c01bc11"));
        QImage f(320, 240, QImage::Format_RGB32);
        f.fill(Qt::black);
        f.setPixelColor(0, 0, Qt::red);
        f.setPixelColor(1, 0, Qt::green);
        f.setPixelColor(2, 0, Qt::blue);
        QCOMPARE(Device::pixels(f).left(6).toHex(), QByteArray("00f8e0071f00"));
        QVERIFY(Device::pixels(QImage(240, 320, QImage::Format_RGB16)).isEmpty());
        QImage tall(240, 320, QImage::Format_RGB16);
        tall.fill(Qt::black);
        tall.setPixelColor(0, 0, Qt::red);
        QCOMPARE(toPanel(tall, 90).pixelColor(319, 0), QColor(Qt::red));
        QCOMPARE(toPanel(tall, 270).pixelColor(0, 239), QColor(Qt::red));
    }
    void layoutGuard() {
        auto p = preset(1);
        auto j = p.json();
        j["rotation"] = 45;
        QVERIFY(!Page::load(j));
        p.items[0].box.moveLeft(-9);
        QVERIFY(!Page::load(p.json()));
        p = preset(2);
        p.items[2].key = "bad";
        QVERIFY(!Page::load(p.json()));
        p = preset(2);
        p.items[2].style = 9;
        QVERIFY(!Page::load(p.json()));
        QCOMPARE(Canvas::reshape({5, 8, 80, 50}, {500, -9}, 0, {320, 240}, false), QRect(240, 0, 80, 50));
        QCOMPARE(Canvas::reshape({5, 8, 80, 50}, {20, 13}, 0, {320, 240}, true), QRect(24, 20, 80, 50));
        QCOMPARE(Canvas::reshape({5, 8, 80, 50}, {-300, -300}, 10, {320, 240}, false), QRect(5, 8, minW, minH));
        QCOMPARE(Canvas::reshape({5, 8, 80, 50}, {-20, -30}, 5, {320, 240}, false), QRect(0, 0, 85, 58));
    }
    void telemetry() {
        const auto v = Sensors::decode(
            R"(sdkData#{"cpu":{"temperature":51,"power":85},"gpu":{"memSize":8,"memUsage":6},"mainboard":{"fan":{"PUMP1":2600,"CPU":915}}})");
        QCOMPARE(v.value("cpu.temp"), 51.);
        QCOMPARE(v.value("fan.pump"), 2600.);
        QCOMPARE(v.value("gpu.mem"), 75.);
        QCOMPARE(v.value("gpu.total"), 8.);
        QCOMPARE(v.value("gpu.free"), 2.);
        QCOMPARE(v.value("fan.cpu"), 915.);
        QVERIFY(!v.contains("cpu.load"));
        QCOMPARE(format(*findMetric("gpu.load"), v), QString("—"));
        QVERIFY(Sensors::decode("unknown#{}").isEmpty());
        QVERIFY(Sensors::decode("sdkData#broken").isEmpty());
    }
    void frameTiming() {
        FrameWindow w;
        qint64 now = 5000000;
        w.record(now);
        for (int i = 0; i < 99; ++i)
            w.record(now += 10000);
        auto stats = w.readings(now);
        QCOMPARE(stats.value("game.fps"), 100.);
        QCOMPARE(stats.value("game.ms"), 10.);
        QVERIFY(!stats.contains("game.low"));
        w.record(now += 50000);
        w.record(now); // A duplicated timestamp cannot invent a frame.
        QCOMPARE(w.readings(now).value("game.low"), 20.);
        QVERIFY(w.readings(now + 2300000).isEmpty());
        w.record(now += 3000000);
        QVERIFY(w.readings(now).isEmpty());
        for (int i = 0; i < 1100; ++i)
            w.record(now += 10000);
        QCOMPARE(w.readings(now).value("game.low"), 100.);
    }
    void clockFormatsAndRollover() {
        const QDateTime end(QDate(2026, 12, 31), QTime(23, 59, 59, 990));
        const auto midnight = end.addMSecs(10);
        GameClock clock{true, true, true, true};
        const auto last = clock.text(end), first = clock.text(midnight);
        QCOMPARE(last.date, QString("2026-12-31"));
        QCOMPARE(last.weekday, QString("周四"));
        QCOMPARE(last.time + last.seconds, QString("23:59:59"));
        QCOMPARE(first.date, QString("2027-01-01"));
        QCOMPARE(first.weekday, QString("周五"));
        QCOMPARE(first.time + first.seconds, QString("00:00:00"));
        QCOMPARE(clock.nextDelay(end.time()), 10);
        QCOMPARE(clock.nextDelay(midnight.time()), 1000);
        clock.year = clock.seconds = false;
        QCOMPARE(clock.nextDelay(QTime(5, 3, 10, 200)), 49800);
        QCOMPARE(clock.text(QDateTime(QDate(2028, 2, 29), QTime(0, 0))).date, QString("02-29"));
        QCOMPARE(clock.text(QDateTime(QDate(2026, 12, 13), QTime(0, 0))).weekday, QString("周日"));

        const auto values = example(0);
        const QDateTime fixed(QDate(2026, 12, 9), QTime(18, 41, 8));
        for (int theme : {GameVram, GameFps, GameHardware}) {
            for (int angle : {0, 90, 180, 270}) {
                auto page = preset(theme, angle);
                QVERIFY(page.hasGameClock());
                QVERIFY(page.clock.date && page.clock.weekday && page.clock.seconds && !page.clock.year);
                // Isolate the header from glyph caching and antialiasing in unrelated hardware readings.
                page.items.resize(1);
                const auto header = page.items.first().box;
                const auto body = QRect(0, header.height(), page.size().width(),
                                        page.size().height() - header.height());
                QImage background(body.size(), QImage::Format_RGB16);
                background.fill(QColor(page.night ? "#191b1b" : "#f4f4f0"));
                QSet<QByteArray> headers;
                for (int mask = 0; mask < 16; ++mask) {
                    page.clock = {bool(mask & 1), bool(mask & 2), bool(mask & 4), bool(mask & 8)};
                    auto restored = Page::load(page.json());
                    QVERIFY(restored && *restored == page);
                    auto image = render(page, values, {}, fixed);
                    QCOMPARE(image.copy(body), background);
                    QCOMPARE(toPanel(image, angle).size(), QSize(320, 240));
                    QCOMPARE(image != render(page, values, {}, fixed.addSecs(1)), page.clock.seconds);
                    QCOMPARE(image != render(page, values, {}, fixed.addDays(1)), page.clock.date || page.clock.weekday);
                    QCOMPARE(image != render(page, values, {}, fixed.addDays(7)), page.clock.date);
                    headers.insert(QByteArray(reinterpret_cast<const char *>(image.constBits()),
                                              header.height() * image.bytesPerLine()));
                }
                // Date off, short or full, independently of weekday and seconds.
                QCOMPARE(headers.size(), 12);
                page.items.first().hidden = true;
                QVERIFY(!page.hasGameClock());
                auto hidden = page;
                hidden.clock = {};
                QVERIFY(page.sameDisplay(hidden));
                QCOMPARE(render(page, values, {}, fixed), render(page, values, {}, midnight));
            }
        }
        auto invalid = preset(GameFps).json();
        invalid["gameClock"] = QJsonObject{{"seconds", 5}};
        QVERIFY(!Page::load(invalid));
        invalid["gameClock"] = 1;
        QVERIFY(!Page::load(invalid));
        QVERIFY(!preset(ClockFace).hasGameClock());
        QVERIFY(!preset(ClockFace).json().contains("gameClock"));
    }
    void clockEditingAndMigration() {
        QTemporaryDir dir;
        const auto file = dir.filePath("old.json");
        QJsonArray pages;
        for (int i = 0; i < ThemeCount; ++i) {
            auto page = preset(i);
            if (i == GameVram)
                page.items[1].label = "我的显存";
            auto json = page.json();
            json.remove("gameClock");
            pages.append(json);
        }
        auto custom = pages.at(GameFps).toObject();
        custom["name"] = "旧副本";
        pages.append(custom);
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(QJsonObject{{"version", 2}, {"active", int(GameFps)}, {"drafts", pages},
                                         {"applied", QJsonArray{pages.at(GameFps)}}}).toJson());
        f.close();
        {
            Studio s(true, file);
            QVERIFY(s.draft().clock.extended());
            s.action("inspect");
            QVERIFY(!s.view().clock.extended());
            s.change("clockSeconds", true);
            QVERIFY(!s.view().clock.seconds);
            s.action("draft");
            s.change("clockSeconds", false);
            s.change("clockYear", true);
            s.change("clockWeekday", false);
            s.change("angle", 90);
            QCOMPARE(s.draft().items, preset(GameFps, 90).items);
            QVERIFY(s.draft().clock.year && !s.draft().clock.seconds && !s.draft().clock.weekday);
            s.action("undo");
            s.action("undo");
            QVERIFY(s.draft().clock.weekday);
            s.action("redo");
            QVERIFY(!s.draft().clock.weekday);
            s.choose(GameHardware);
            QVERIFY(s.draft().clock.seconds && !s.draft().clock.year);
            s.choose(GameVram);
            QVERIFY(!s.draft().clock.extended());
            QCOMPARE(s.draft().items.at(1).label, QString("我的显存"));
            s.choose(ThemeCount);
            QVERIFY(!s.draft().clock.extended());
            s.choose(GameFps);
            QVERIFY(s.copyTheme("带日期的副本"));
            s.save();
        }
        Studio s(true, file);
        QVERIFY(s.draft().clock.year && s.draft().clock.date && !s.draft().clock.seconds && !s.draft().clock.weekday);
        s.change("clockSeconds", true);
        s.choose(GameFps);
        QVERIFY(!s.draft().clock.seconds);
        s.change("clockYear", false);
        s.change("clockDate", false);
        QVERIFY(!s.ui()["dirty"].toBool());
        s.change("clockWeekday", true);
        QVERIFY(s.ui()["dirty"].toBool());
    }
    void clockPreviewWithoutSampling() {
        Studio s(true);
        s.choose(GameHardware);
        QSignalSpy samples(&s, &Studio::readingsChanged);
        const auto before = s.image();
        QTRY_VERIFY_WITH_TIMEOUT(s.image() != before, 1900);
        QCOMPARE(samples.size(), 0);
        QCOMPARE(s.image(), render(s.view(), s.readings(), s.trends(), s.imageTime()));
        s.layerAction(0, "visibility");
        QVERIFY(!s.ui()["hasGameClock"].toBool());
        s.action("undo");
        s.moveLayer(0, 3);
        QVERIFY(s.draft().hasGameClock());
        s.change("style", Number);
        QVERIFY(!s.draft().hasGameClock());
    }
    void gameEditing() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("game.json");
        auto sample = example(0);
        for (int t : {GameVram, GameFps, GameHardware}) {
            auto p = preset(t);
            QVERIFY(p.needsFrames() == (t != GameHardware));
            const auto original = render(p, sample, {});
            p.night = !p.night;
            QVERIFY(original != render(p, sample, {}));
            QVERIFY(!p.sameDisplay(preset(t)));
            auto invalid = p.json();
            invalid["vramAlert"] = 101;
            QVERIFY(!Page::load(invalid));
            auto warning = sample;
            warning["gpu.mem"] = 90;
            p.vramAlert = 90;
            auto hit = render(p, warning, {});
            p.vramAlert = 91;
            QVERIFY(hit != render(p, warning, {}));
            auto without = p;
            without.items[1].hidden = true;
            QVERIFY(render(without, sample, {}) != render(p, sample, {}));
            without.items.removeAt(1);
            QVERIFY(render(without, sample, {}) != render(p, sample, {}));
            auto reordered = p;
            reordered.items.move(1, 4);
            const auto now = QDateTime::currentDateTime();
            QCOMPARE(render(reordered, sample, {}, now), render(p, sample, {}, now));
            auto extreme = sample;
            extreme["gpu.mem"] = 100;
            extreme["game.fps"] = 1024;
            extreme["gpu.power"] = 1000;
            for (const auto &m : catalog()) {
                p.items.last().key = m.key;
                QVERIFY(!render(p, extreme, {}).isNull());
            }
        }
        Page copy;
        {
            Studio s(true, path);
            s.choose(GameFps);
            QCOMPARE(s.ui()["gameIds"].toList().size(), 3);
            QCOMPARE(s.draft().items.last().key, QString("fan.pump"));
            s.change("night", false);
            s.change("vramAlert", 85);
            s.change("angle", 90);
            QVERIFY(!s.draft().night);
            QCOMPARE(s.draft().vramAlert, 85);
            QCOMPARE(s.draft().items, preset(GameFps, 90).items);
            s.select(s.ui()["corner"].toInt());
            s.change("metric", s.ui()["metrics"].toStringList().indexOf("CPU + GPU 功耗"));
            QCOMPARE(s.draft().items.last().key, QString("pair.power"));
            s.action("undo");
            QCOMPARE(s.draft().items.last().key, QString("fan.pump"));
            s.action("redo");
            s.moveLayer(s.selected(), 0);
            QCOMPARE(s.ui()["corner"].toInt(), 0);
            s.action("remove");
            QCOMPARE(s.ui()["corner"].toInt(), -1);
            s.action("undo");
            QVERIFY(s.copyTheme("游戏副本"));
            s.favorite(ThemeCount);
            s.rotatePage(GameVram);
            s.rotatePage(ThemeCount);
            copy = s.draft();
            s.save();
        }
        Studio restored(true, path);
        QVERIFY(restored.draft() == copy);
        QCOMPARE(restored.ui()["playIds"].toList(), QVariantList({int(GameVram), int(ThemeCount)}));
    }
    void oldCustomThemesMoveAfterGames() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("v04.json");
        QJsonArray pages;
        for (int i = 0; i < 14; ++i)
            pages.append(preset(i).json());
        Page custom = preset(Glow);
        custom.name = "原自定义";
        pages.append(custom.json());
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(QJsonObject{{"version", 2},
                                          {"drafts", pages},
                                          {"active", 14},
                                          {"favorites", QJsonArray{14, 2}},
                                          {"cycle", QJsonArray{14, 3}},
                                          {"applied", QJsonArray{custom.json()}}})
                    .toJson());
        f.close();
        Studio s(true, path);
        QVERIFY(s.draft() == custom);
        QCOMPARE(s.ui()["active"].toInt(), int(ThemeCount));
        QCOMPARE(s.ui()["fav"].toList(), QVariantList({int(ThemeCount), 2}));
        QCOMPARE(s.ui()["playIds"].toList(), QVariantList({int(ThemeCount), 3}));
        s.choose(GameVram);
        QCOMPARE(s.draft().theme, int(GameVram));
        s.action("inspect");
        QVERIFY(s.view() == custom);
    }
    void editor() {
        Studio s(true);
        s.choose(Violet);
        auto base = s.draft();
        s.beginDrag();
        s.drag({0, 0, 140, 100});
        s.drag({8, 8, 140, 120});
        s.endDrag();
        QCOMPARE(s.draft().items[0].box, QRect(8, 8, 140, 120));
        s.action("undo");
        QVERIFY(s.draft() == base);
        s.action("redo");
        QCOMPARE(s.draft().items[0].box, QRect(8, 8, 140, 120));
        s.change("metric", 2);
        s.change("style", Trend);
        s.change("label", "主读数");
        s.change("accent", "#abcdef");
        s.action("duplicate");
        QCOMPARE(s.draft().items.size(), 7);
        QCOMPARE(s.selected(), 6);
        s.action("down");
        QCOMPARE(s.selected(), 5);
        s.action("remove");
        QCOMPARE(s.draft().items.size(), 6);
        auto custom = s.draft();
        s.choose(0);
        s.change("angle", 90);
        QCOMPARE(s.draft().size(), QSize(240, 320));
        s.choose(1);
        QVERIFY(s.draft() == custom);
        s.action("reset");
        QVERIFY(s.draft() == base);
        s.action("undo");
        QVERIFY(s.draft() == custom);
    }
    void layerEditsAndPersistence() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("layers.json");
        Page saved;
        {
            Studio s(true, path);
            auto initial = s.draft();
            auto less = initial;
            less.items.removeAt(3);
            s.layerAction(3, "remove");
            QVERIFY(s.draft() == less);
            QCOMPARE(s.selected(), 0);
            s.action("undo");
            QVERIFY(s.draft() == initial);
            s.action("redo");
            QVERIFY(s.draft() == less);
            s.moveLayer(4, 1);
            QCOMPARE(s.selected(), 1);
            QCOMPARE(s.draft().items.at(1).key, less.items.at(4).key);
            s.action("undo");
            QVERIFY(s.draft() == less);
            s.layerAction(2, "lock");
            auto fixed = s.draft();
            QVERIFY(fixed.items.at(2).locked);
            s.change("x", 0);
            s.setLabel("ignored");
            s.beginDrag();
            s.drag({0, 12, 80, 50});
            s.endDrag();
            s.action("up");
            s.action("remove");
            s.moveLayer(2, 4);
            s.moveLayer(-1, 0);
            s.layerAction(233, "remove");
            QVERIFY(s.draft() == fixed);
            s.layerAction(2, "visibility");
            saved = s.draft();
            QVERIFY(saved.items.at(2).hidden);
            fixed.items.removeAt(2);
            QCOMPARE(render(saved, example(0), {}), render(fixed, example(0), {}));
            s.action("duplicate");
            QVERIFY(!s.draft().items.last().hidden && !s.draft().items.last().locked);
            QCOMPARE(s.draft().items.last().key, saved.items.at(2).key);
            s.action("undo");
            s.save();
        }
        Studio restored(true, path);
        QVERIFY(restored.draft() == saved);
        auto json = saved.json();
        auto items = json["items"].toArray();
        auto oldItem = items.at(2).toObject();
        oldItem.remove("hidden");
        oldItem.remove("locked");
        items.replace(2, oldItem);
        json["items"] = items;
        auto old = Page::load(json);
        QVERIFY(old && !old->items.at(2).hidden && !old->items.at(2).locked);
    }
    void arrangeAndLock() {
        for (int angle : {0, 90, 180, 270}) {
            auto original = preset(VioletEight, angle);
            Page p = original;
            p.items.clear();
            for (int n = 1; n <= maxPieces; ++n) {
                p.items << original.items.at((n - 1) % original.items.size());
                QVERIFY(p.arrange());
                QVERIFY(Page::load(p.json()).has_value());
                for (int i = 0; i < n; ++i)
                    for (int j = 0; j < i; ++j)
                        QVERIFY(!p.items.at(i).box.intersects(p.items.at(j).box));
            }
            original.items.first().locked = true;
            original.items.last().hidden = true;
            p = original;
            QVERIFY(p.arrange());
            QVERIFY(p.items.first() == original.items.first());
            QVERIFY(p.items.last() == original.items.last());
            for (int i = 1; i < p.items.size() - 1; ++i)
                for (int j = 0; j < i; ++j)
                    QVERIFY(!p.items.at(i).box.intersects(p.items.at(j).box));
            p.items.first().box = QRect(QPoint(), p.size());
            const auto full = p;
            QVERIFY(!p.arrange());
            QVERIFY(p == full);
        }
        Studio s(true);
        s.action("remove");
        const auto before = s.draft();
        s.action("arrange");
        QVERIFY(s.draft() != before);
        s.action("undo");
        QVERIFY(s.draft() == before);
    }
    void emptyAndHiddenDrafts() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("blank.json");
        {
            Studio s(true, path);
            s.start();
            QTRY_VERIFY(s.ui()["present"].toBool());
            auto initial = s.draft();
            s.push();
            QTRY_VERIFY(s.ui()["hasApplied"].toBool());
            for (int i = 0; i < initial.items.size(); ++i)
                s.layerAction(i, "visibility");
            QVERIFY(!s.draft().hasVisibleItems());
            QVERIFY(!s.ui()["emptyPage"].toString().isEmpty());
            s.push();
            QVERIFY(!s.ui()["sending"].toBool());
            s.action("inspect");
            s.moveLayer(3, 1);
            s.layerAction(4, "remove");
            s.action("arrange");
            QVERIFY(s.view() == initial);
            QCOMPARE(s.draft().items.size(), initial.items.size());
            QVERIFY(!s.draft().hasVisibleItems());
            s.action("draft");
            s.rotatePage(VioletEight);
            s.choose(Glow);
            s.rotatePage(Glow);
            QVERIFY(!s.ui()["emptyPage"].toString().isEmpty());
            s.choose(VioletEight);
            for (int i = 0; i < initial.items.size(); ++i)
                s.layerAction(0, "remove");
            QCOMPARE(s.selected(), -1);
            s.action("duplicate");
            QVERIFY(s.draft().items.isEmpty());
            s.action("undo");
            QCOMPARE(s.draft().items.size(), 1);
            s.action("redo");
            s.save();
        }
        Studio s(true, path);
        QVERIFY(s.draft().items.isEmpty());
        QCOMPARE(s.selected(), -1);
        s.action("add");
        QCOMPARE(s.selected(), 0);
        QVERIFY(s.draft().hasVisibleItems());
        QVERIFY(s.ui()["emptyPage"].toString().isEmpty());
    }
    void mouseDragAndResize() {
        QQuickWindow w;
        w.resize(640, 480);
        Studio s(true);
        s.choose(Violet);
        Canvas canvas;
        canvas.setSize({640, 480});
        canvas.setStudio(&s);
        canvas.setParentItem(w.contentItem());
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QTest::mousePress(&w, Qt::LeftButton, {}, QPoint(96, 100));
        QTest::mouseMove(&w, QPoint(136, 120));
        QTest::mouseRelease(&w, Qt::LeftButton, {}, QPoint(136, 120));
        QCOMPARE(s.draft().items[0].box, QRect(26, 16, 94, 88));
        QTest::mousePress(&w, Qt::LeftButton, {}, QPoint(240, 208));
        QTest::mouseMove(&w, QPoint(280, 226));
        QTest::mouseRelease(&w, Qt::LeftButton, {}, QPoint(280, 226));
        QCOMPARE(s.draft().items[0].box, QRect(26, 16, 114, 97));
        QTest::keyClick(&w, Qt::Key_Right);
        QCOMPARE(s.draft().items[0].box.x(), 27);
        s.action("undo");
        s.action("undo");
        s.action("undo");
        QVERIFY(s.draft() == preset(Violet));
        s.action("duplicate");
        const int top = s.selected();
        QTest::mouseClick(&w, Qt::LeftButton, {}, QPoint(90, 90));
        QCOMPARE(s.selected(), top);
        s.action("lock");
        QTest::mouseClick(&w, Qt::LeftButton, {}, QPoint(90, 90));
        QCOMPARE(s.selected(), 0);
        s.layerAction(top, "lock");
        s.action("visibility");
        QTest::mouseClick(&w, Qt::LeftButton, {}, QPoint(90, 90));
        QCOMPARE(s.selected(), 0);
    }
    void pushIsolation() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto file = temp.filePath("test.json");
        Page edit;
        {
            Studio s(true, file);
            s.start();
            QTRY_VERIFY(s.ui()["present"].toBool());
            s.push();
            QTRY_VERIFY(s.ui()["hasApplied"].toBool());
            QVERIFY(s.ui()["stream"].toBool());
            auto snapshot = s.draft();
            s.action("lock");
            QVERIFY(!s.ui()["dirty"].toBool());
            s.action("visibility");
            QVERIFY(s.ui()["dirty"].toBool());
            s.action("undo");
            s.action("undo");
            QCOMPARE(s.image(), render(snapshot, s.readings(), s.trends()));
            s.change("x", 24);
            s.change("style", Number);
            edit = s.draft();
            QVERIFY(s.ui()["dirty"].toBool());
            s.action("inspect");
            QVERIFY(s.view() == snapshot);
            s.action("remove");
            QVERIFY(s.view() == snapshot);
            s.action("draft");
            QVERIFY(s.view() == edit);
            s.configure("light", 59);
            s.configure("period", 16);
            s.configure("snap", true);
            s.action("disconnect");
            QTRY_VERIFY(!s.ui()["linked"].toBool());
            s.save();
        }
        Studio restored(true, file);
        QVERIFY(restored.draft() == edit);
        QVERIFY(restored.snapping());
        QCOMPARE(restored.ui()["light"].toInt(), 59);
        restored.action("inspect");
        QVERIFY(restored.view() == preset(VioletEight));
    }
    void powerAggregationAndLimits() {
        Values v{{"cpu.power", 21.09}, {"gpu.power", 31}};
        derivePower(v);
        QCOMPARE(v["pair.power"], 52.09);
        v["gpu.power"] = 31.48;
        derivePower(v);
        QCOMPARE(format(*findMetric("pair.power"), v), QString("52"));
        v.remove("gpu.power");
        derivePower(v);
        QVERIFY(!v.contains("pair.power"));
        v["gpu.power"] = 0;
        derivePower(v);
        QCOMPARE(v["pair.power"], 21.09);
        Studio s(true);
        s.choose(PowerScope);
        s.select(1);
        s.change("mid", 40);
        s.change("high", 110);
        s.change("peak", 190);
        auto p = s.draft();
        auto scale = p.items[1].limits;
        QVERIFY(scale.enabled && scale.valid());
        QCOMPARE(scale.peak, 190);
        QCOMPARE(scale.mid, 40);
        QCOMPARE(scale.high, 110);
        QVERIFY(powerColor(scale, 39, false) != powerColor(scale, 40, false));
        QVERIFY(powerColor(scale, 110, false) != powerColor(scale, 190, false));
        s.change("high", 555);
        QCOMPARE(s.draft().items[1].limits.high, 189);
        s.action("undo");
        QVERIFY(s.draft() == p);
        s.change("tint", false);
        QVERIFY(!s.draft().items[1].limits.enabled);
    }
    void v1MigrationAndLibrary() {
        QTemporaryDir tmp;
        const QString file = tmp.filePath("config.json");
        auto p = preset(Paper);
        p.items[1].label = "旧标签";
        QJsonObject legacy{{"version", 1},
                           {"active", 0},
                           {"drafts", QJsonArray{p.json(), preset(Violet).json(), preset(Night).json()}},
                           {"cycle", 5},
                           {"applied", QJsonArray{p.json()}}};
        auto oldPages = legacy["drafts"].toArray();
        for (int idx = 0; idx < 3; idx++) {
            auto old = oldPages[idx].toObject();
            old.remove("name");
            auto items = old["items"].toArray();
            for (int i = 0; i < items.size(); i++) {
                auto piece = items[i].toObject();
                for (auto key : {"mid", "high", "peak", "tint"})
                    piece.remove(key);
                items[i] = piece;
            }
            old["items"] = items;
            oldPages[idx] = old;
        }
        legacy["drafts"] = oldPages;
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(legacy).toJson());
        f.close();
        {
            Studio s(true, file);
            QVERIFY(s.draft() == p);
            QCOMPARE(s.ui()["playIds"].toList(), QVariantList({0, 2}));
            s.choose(Glow);
            s.favorite(Glow);
            QVERIFY(s.copyTheme("夜间模式"));
            QVERIFY(!s.copyTheme("夜间模式"));
            s.change("angle", 270);
            s.change("x", 15);
            QVERIFY(s.renameTheme("我的双环"));
            s.action("undo");
            QCOMPARE(s.draft().title(), QString("我的双环"));
            s.favorite(ThemeCount);
            s.rotatePage(ThemeCount);
            s.save();
            QVERIFY(QFile::exists(file + ".v1.bak"));
        }
        Studio s(true, file);
        QCOMPARE(s.draft().title(), QString("我的双环"));
        QCOMPARE(s.draft().rotation, 270);
        QCOMPARE(s.ui()["fav"].toList(), QVariantList({int(Glow), int(ThemeCount)}));
        QCOMPARE(s.ui()["playIds"].toList(), QVariantList({0, 2, int(ThemeCount)}));
        s.action("inspect");
        QVERIFY(s.view() == p);
        s.action("draft");
        s.removeCustom();
        QCOMPARE(s.ui()["themes"].toStringList().size(), int(ThemeCount));
        QCOMPARE(s.ui()["fav"].toList(), QVariantList{QVariant(int(Glow))});
        s.choose(0);
        QVERIFY(s.draft() == p);
    }
    void multiThemePush() {
        QTemporaryDir tmp;
        auto path = tmp.filePath("multi.json");
        Studio s(true, path);
        s.start();
        QTRY_VERIFY(s.ui()["present"].toBool());
        s.choose(PowerScope);
        s.configure("cycle", true);
        s.rotatePage(Glow);
        s.rotatePage(Amber);
        s.rotatePage(VioletEight);
        s.rotatePage(Glow);
        s.push();
        QTRY_VERIFY(s.ui()["stream"].toBool());
        QVERIFY(!s.ui()["dirty"].toBool());
        s.choose(Amber);
        s.change("label", "测试");
        QVERIFY(s.ui()["dirty"].toBool());
        s.action("inspect");
        QCOMPARE(s.view().theme, int(PowerScope));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const auto saved = QJsonDocument::fromJson(f.readAll()).object();
        auto pages = saved["applied"].toArray();
        QCOMPARE(pages.size(), 4);
        QCOMPARE(pages[1].toObject()["theme"].toInt(), int(Amber));
        QCOMPARE(pages[3].toObject()["theme"].toInt(), int(Glow));
    }
    void monitorPipe() {
        QTemporaryDir tmp;
        const QString pipe = "DPcool.Test." + QUuid::createUuid().toString(QUuid::WithoutBraces);
        QProcess process;
        process.setCreateProcessArgumentsModifier(
            [](QProcess::CreateProcessArguments *args) { args->flags |= CREATE_NO_WINDOW; });
        process.start(QCoreApplication::applicationDirPath() + "/DPcoolService.exe",
                      {"--simulate", pipe, tmp.filePath("monitor.json")});
        QVERIFY(process.waitForStarted());
        Monitor client(false, pipe, quint32(process.processId()));
        QJsonObject reply;
        connect(&client, &Monitor::response, &client, [&](QJsonObject r) { reply = r; });
        client.start();
        QTRY_VERIFY_WITH_TIMEOUT(reply["online"].toBool(), 5000);
        QVERIFY(!reply["stream"].toBool());
        QCOMPARE(reply["source"].toString(), QString("服务模拟"));
        client.request({{"op", "push"}, {"pages", QJsonArray{preset(VioletEight).json()}}});
        QVERIFY2(reply["stream"].toBool(), qPrintable(reply["error"].toString()));
        QCOMPARE(reply["display"].toObject()["pages"].toArray().size(), 1);
        QVERIFY(reply["gameLayouts"].toBool());
        QVERIFY(reply["gameClock"].toBool());
        QJsonArray games;
        for (int t : {GameVram, GameFps, GameHardware})
            games.append(preset(t).json());
        client.request({{"op", "push"}, {"pages", games}});
        QVERIFY2(reply["stream"].toBool(), qPrintable(reply["error"].toString()));
        QCOMPARE(reply["display"].toObject()["pages"].toArray(), games);
        QVERIFY(reply["values"].toObject().contains("game.fps"));
        client.request({{"op", "disconnect"}});
        QVERIFY(reply["online"].toBool() && !reply["linked"].toBool());
        client.request({{"op", "finishLocal"}});
        client.stop();
        process.closeWriteChannel();
        QVERIFY(process.waitForFinished(5000));
        QCOMPARE(process.exitCode(), 0);
    }
    void failedPushKeepsLast() {
        Studio s(true);
        s.push();
        QVERIFY(!s.ui()["hasApplied"].toBool());
        s.start();
        QTRY_VERIFY(s.ui()["present"].toBool());
        s.push();
        QTRY_VERIFY(s.ui()["stream"].toBool());
        auto good = s.draft();
        s.choose(Night);
        s.push();
        s.action("disconnect");
        QTRY_VERIFY(!s.ui()["linked"].toBool());
        s.action("inspect");
        QVERIFY(s.view() == good);
    }
};
QTEST_MAIN(Checks)
#include "core.moc"
