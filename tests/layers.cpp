#include "canvas.h"
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QtTest>

using namespace dp;

namespace {
QQuickItem *findVisual(QQuickItem *root, const QString &name) {
    if (root->objectName() == name && root->isVisible())
        return root;
    for (auto *child : root->childItems())
        if (auto *match = findVisual(child, name))
            return match;
    return nullptr;
}
} // namespace

class LayerTests : public QObject {
    Q_OBJECT
    Studio studio{true};
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    QQuickItem *list = nullptr;
    QString folder;
    QQuickItem *item(const QString &name) { return findVisual(window->contentItem(), name); }
    QPoint row(int index) {
        const int stride =
            int(list->property("currentItem").value<QQuickItem *>()->height()) + list->property("spacing").toInt();
        return list->mapToScene(QPointF(52, stride * index + 14 - list->property("contentY").toReal())).toPoint();
    }
    void click(const QString &name) {
        QTRY_VERIFY2_WITH_TIMEOUT(item(name), qPrintable(name), 1000);
        auto *button = item(name);
        auto pos = button->mapToScene(button->boundingRect().center()).toPoint();
        QTest::mouseMove(window, pos);
        QTest::mouseClick(window, Qt::LeftButton, {}, pos);
        QCoreApplication::processEvents();
    }
    void capture(const QString &name) {
        QTest::qWait(80);
        QVERIFY(window->grabWindow().save(folder + "/" + name + ".png"));
    }

  private slots:
    void initTestCase() {
        QQuickStyle::setStyle("Basic");
        QFont font("Microsoft YaHei UI");
        font.setPixelSize(14);
        QApplication::setFont(font);
        qmlRegisterType<Canvas>("DPcool", 1, 0, "Lcd");
        qmlRegisterUncreatableType<Studio>("DPcool", 1, 0, "Studio", "Provided by the application");
        studio.start();
        QTRY_VERIFY(studio.ui()["present"].toBool());
        engine.rootContext()->setContextProperty("backend", &studio);
        engine.load(QUrl("qrc:/qml/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(1240, 812);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(150);
        list = item("layerList");
        QVERIFY(list && list->property("currentItem").value<QQuickItem *>());
        folder = QCoreApplication::applicationDirPath() + "/smoke";
        QVERIFY(QDir().mkpath(folder));
    }
    void init() {
        window->resize(1240, 812);
        studio.choose(VioletEight);
        studio.action("reset");
        studio.select(0);
        QTest::qWait(70);
    }
    void deleteAndUndo() {
        auto original = studio.draft();
        auto less = original;
        less.items.removeAt(2);
        QTest::mouseMove(window, row(2));
        QTest::qWait(60);
        click("remove_2");
        QVERIFY(studio.draft() == less);
        QCOMPARE(studio.selected(), 0);
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QTRY_VERIFY(studio.draft() == original);
        QTest::mouseClick(window, Qt::LeftButton, {}, row(2));
        QCOMPARE(studio.selected(), 2);
        QTest::keyClick(window, Qt::Key_Delete);
        QVERIFY(studio.draft() == less);
        click("autoArrange");
        QVERIFY(studio.draft() != less);
        capture("arranged");
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QVERIFY(studio.draft() == less);
    }
    void contextMenu() {
        const auto initial = studio.draft();
        const auto at = row(2) + QPoint(143, 0);
        QTest::mouseMove(window, at);
        QTest::qWait(50);
        QTest::mouseClick(window, Qt::RightButton, {}, at);
        QTRY_VERIFY(item("menu_remove"));
        QCOMPARE(studio.selected(), 2);
        capture("layers");
        click("menu_duplicate");
        QCOMPARE(studio.draft().items.size(), initial.items.size() + 1);
        QCOMPARE(studio.draft().items.last().key, initial.items.at(2).key);
        QTest::mouseClick(window, Qt::RightButton, {}, row(3));
        click("menu_remove");
        QCOMPARE(studio.draft().items.size(), initial.items.size());
        QCOMPARE(studio.draft().items.at(3).key, initial.items.at(4).key);
        QTest::mouseClick(window, Qt::RightButton, {}, row(1));
        click("menu_edit");
        QTRY_VERIFY_WITH_TIMEOUT(item("metric")->hasActiveFocus() || item("metric")->property("down").toBool(),
                                 1000);
        QTest::keyClick(window, Qt::Key_Escape);
    }
    void showHideAndLock() {
        click("visibility_0");
        QVERIFY(studio.draft().items.first().hidden);
        click("visibility_0");
        QVERIFY(!studio.draft().items.first().hidden);
        click("lock_0");
        QVERIFY(studio.draft().items.first().locked);
        QVERIFY(!item("remove_0")->isEnabled());
        QTest::mousePress(window, Qt::LeftButton, {}, row(0));
        QTest::mouseMove(window, row(3), 50);
        QTest::mouseRelease(window, Qt::LeftButton, {}, row(3));
        QVERIFY(studio.draft().items.first().locked);
        click("lock_0");
        QVERIFY(!studio.draft().items.first().locked);
    }
    void reorder() {
        auto expected = studio.draft();
        expected.items.move(1, 5);
        QTest::mousePress(window, Qt::LeftButton, {}, row(1));
        QTest::mouseMove(window, row(3), 30);
        QTest::mouseMove(window, row(5), 30);
        QTest::mouseRelease(window, Qt::LeftButton, {}, row(5));
        QVERIFY(studio.draft() == expected);
        QCOMPARE(studio.selected(), 5);
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QVERIFY(studio.draft() == preset(VioletEight));
        QTest::mousePress(window, Qt::LeftButton, {}, row(2));
        QTest::mouseMove(window, row(4), 30);
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::mouseMove(window, row(6), 30);
        QTest::mouseRelease(window, Qt::LeftButton, {}, row(6));
        QVERIFY(studio.draft() == preset(VioletEight));
    }
    void longList() {
        window->resize(940, 614);
        for (int n = 8; n < maxPieces; ++n)
            studio.action("add");
        studio.select(0);
        QTest::qWait(160);
        const auto start = row(0);
        const auto end = list->mapToScene(QPointF(55, list->height() - 3)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, {}, start);
        QTest::mouseMove(window, end, 20);
        QTRY_VERIFY_WITH_TIMEOUT(list->property("contentY").toReal() > 100, 1200);
        QTest::mouseRelease(window, Qt::LeftButton, {}, end);
        QVERIFY(studio.selected() >= 6);
        QCOMPARE(studio.draft().items.at(studio.selected()).key, QString("cpu.load"));
    }
    void gameControls() {
        window->resize(1240, 812);
        studio.choose(GameFps);
        QTest::qWait(90);
        QVERIFY(item("vramAlert"));
        QVERIFY(item("gameCorner"));
        QVERIFY(studio.draft().night);
        click("gameNight");
        QTRY_VERIFY(!studio.draft().night);
        auto *control = item("gameCorner");
        const auto idx = studio.ui()["metrics"].toStringList().indexOf("CPU 风扇");
        QVERIFY(QMetaObject::invokeMethod(control, "activated", Q_ARG(int, int(idx))));
        QCOMPARE(studio.draft().items.last().key, QString("fan.cpu"));
        studio.action("undo");
        QCOMPARE(studio.draft().items.last().key, QString("fan.pump"));
        studio.choose(GameHardware);
        QVERIFY(!studio.draft().needsFrames());
        click("gameNight");
        QTRY_VERIFY(studio.draft().night);
        studio.choose(VioletEight);
    }
    void gameClockControls() {
        for (int theme : {GameVram, GameFps, GameHardware}) {
            studio.choose(theme);
            studio.action("reset");
            QTest::qWait(75);
            QVERIFY(item("clockFormat") && item("clockFormat")->isEnabled());
            click("clockDate");
            QTRY_VERIFY(!studio.draft().clock.date);
            QVERIFY(!item("clockFormat")->isEnabled());
            click("clockDate");
            click("clockWeekday");
            click("clockSeconds");
            QVERIFY(!studio.draft().clock.seconds && !studio.draft().clock.weekday);
            QVERIFY(QMetaObject::invokeMethod(item("clockFormat"), "activated", Q_ARG(int, 1)));
            QVERIFY(studio.draft().clock.year);
            click("clockWeekday");
            studio.select(-1);
            if (theme == GameFps)
                capture("clock-long");
            click("clockSeconds");
            studio.change("angle", 90);
            QVERIFY(studio.draft().clock.seconds && studio.draft().clock.year);
            if (theme == GameHardware) {
                window->resize(940, 614);
                capture("clock-portrait");
                const auto *choice = item("clockFormat");
                QVERIFY(choice);
                QVERIFY(choice->mapToScene(choice->boundingRect().topRight()).x() <= window->width());
                click("clockSeconds");
                QVERIFY(!studio.draft().clock.seconds);
            }
        }
        studio.choose(VioletEight);
        QVERIFY(!item("clockDate") && !item("clockSeconds"));
    }
    void emptyCanvas() {
        QVERIFY(item("apply")->isEnabled());
        for (int n = 0; n < 8; ++n) {
            QTest::qWait(35);
            click("remove_0");
        }
        QVERIFY(studio.draft().items.isEmpty());
        QVERIFY(!item("apply")->isEnabled());
        capture("empty");
        click("firstLayer");
        QTRY_VERIFY_WITH_TIMEOUT(item("apply")->isEnabled(), 1000);
        QCOMPARE(studio.draft().items.size(), 1);
        QCOMPARE(studio.selected(), 0);
    }
};
QTEST_MAIN(LayerTests)
#include "layers.moc"
