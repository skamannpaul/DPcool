#include "canvas.h"
#include "render.h"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QMenu>
#include <QPainter>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QSystemTrayIcon>
#include <QLocalSocket>
#include <QLocalServer>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QTemporaryDir>
#include <QDataStream>
#include <QBuffer>
#include <windows.h>
#include <dwmapi.h>
using namespace dp;

namespace {
void gameSheet(const QString &dir) {
    // Exercise the LCD renderer itself, including the threshold boundary in each layout.
    QImage sheet(1056, 628, QImage::Format_RGB32);
    sheet.fill(QColor("#16171c"));
    QPainter painter(&sheet);
    QFont font("Microsoft YaHei UI");
    font.setBold(true);
    font.setPixelSize(18);
    painter.setFont(font);
    painter.setPen(QColor("#f7f8f3"));
    for (int i = 0; i < 3; ++i) {
        const auto theme = GameVram + i;
        const int x = 24 + i * 344;
        auto page = preset(theme);
        painter.drawText(x, 36, page.title());
        for (int row = 0; row < 2; ++row) {
            page.night = row != 0;
            auto v = example(0);
            if (row) {
                v["gpu.used"] = 11.6;
                v["gpu.free"] = .4;
                v["gpu.mem"] = 100. * 11.6 / 12.;
                v["game.fps"] = 57;
                v["game.low"] = 29;
                v["game.ms"] = 17.5;
                v["gpu.load"] = 99;
                v["gpu.temp"] = 76;
                v["gpu.power"] = 241;
                derivePower(v);
            }
            auto image = render(page, v, {});
            painter.drawImage(x, 54 + row * 262, image);
            image.save(dir + (row ? "/alert-" : "/game-") + QString::number(theme) + ".png");
        }
    }
    font.setPixelSize(14);
    font.setBold(false);
    painter.setFont(font);
    painter.setPen(QColor("#cdced6"));
    painter.drawText(
        24, 599, "DPcool  0.5.1    /    320 × 240    /    模拟数据　　　 上排为日间模式， 下排为夜间模式与显存预警");
    painter.end();
    sheet.save(dir + "/game-layouts.png");
}
void previewSheet(const QString &dir, int angle) {
    bool portrait = angle == 90;
    const int cw = portrait ? 262 : 346, ch = portrait ? 366 : 288;
    QImage sheet(cw * 4 + 12, ch * ((ThemeCount - VioletEight + 4) / 4) + 12, QImage::Format_RGB32);
    sheet.fill(QColor("#111219"));
    QPainter p(&sheet);
    p.setRenderHint(QPainter::Antialiasing);
    auto title = [&](QString text, int x, int y, int size, QColor color) {
        QFont f("Microsoft YaHei UI");
        f.setPixelSize(size);
        f.setBold(true);
        p.setFont(f);
        p.setPen(color);
        p.drawText(x, y, text);
    };
    title("DPcool", 24, 65, 34, QColor("#ccb1ff"));
    title("水冷屏主题", 24, 111, 26, Qt::white);
    title(portrait ? "240 × 320" : "320 × 240", 24, 161, 18, QColor("#c1becd"));
    title("v0.5.1   /   高负载模拟", 24, 195, 15, QColor("#b7b6c7"));
    History h;
    Values v;
    for (int i = -29; i <= 0; i++) {
        v = example(i);
        v["cpu.temp"] = 78;
        v["gpu.temp"] = 72;
        v["cpu.load"] = 62;
        v["gpu.load"] = 100;
        v["cpu.power"] += 47;
        v["gpu.power"] += 80;
        v["ram.load"] = 68;
        v["ram.used"] = 21.8;
        v["ram.free"] = 10.2;
        v["fan.pump"] = 2860;
        derivePower(v);
        for (auto it = v.cbegin(); it != v.cend(); ++it)
            h[it.key()].append(it.value());
    }
    for (int i = VioletEight; i < ThemeCount; i++) {
        auto page = preset(i, angle);
        int pos = i - VioletEight + 1;
        int x = 18 + cw * (pos % 4), y = 18 + ch * (pos / 4);
        auto image = render(page, v, h);
        p.drawImage(x, y, image);
        title(page.title(), x, y + image.height() + 26, 15, QColor("#e8e8f5"));
    }
    p.end();
    sheet.save(dir + (portrait ? "/vertical.png" : "/themes.png"));
}
void writeIcon(const QString &file) {
    QFile dst(file);
    if (!dst.open(QIODevice::WriteOnly))
        return;
    QDataStream stream(&dst);
    stream.setByteOrder(QDataStream::LittleEndian);
    QList<QByteArray> parts;
    QList<int> sizes = {16, 24, 32, 48, 64, 128, 256};
    quint32 off = 6 + 16 * quint32(sizes.size());
    stream << quint16(0) << quint16(1) << quint16(sizes.size());
    for (int px : sizes) {
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        logo(px).save(&buffer, "PNG");
        stream << quint8(px) << quint8(px) << quint16(0) << quint16(1) << quint16(32) << quint32(bytes.size())
               << off;
        parts << bytes;
        off += quint32(bytes.size());
    }
    for (const auto &bytes : parts)
        dst.write(bytes);
}
QString logName;
int warnings = 0;
void logMessage(QtMsgType type, const QMessageLogContext &, const QString &message) {
    QFile f(logName);
    if (f.open(QIODevice::WriteOnly | QIODevice::Append))
        f.write(message.toUtf8() + "\n");
    if ((type == QtWarningMsg || type == QtCriticalMsg) &&
        (message.contains("qml", Qt::CaseInsensitive) || message.contains("TypeError")))
        ++warnings;
}
} // namespace
int main(int argc, char **argv) {
    for (int i = 1; i < argc; ++i)
        if (QByteArray(argv[i]) == "offscreen" && qEnvironmentVariableIsEmpty("QT_QPA_FONTDIR"))
            qputenv("QT_QPA_FONTDIR", qgetenv("WINDIR") + "/Fonts");
    QApplication app(argc, argv);
    app.setOrganizationName("DPcool");
    app.setApplicationName("DPcool");
    app.setApplicationVersion("0.5.1");
    app.setWindowIcon(QIcon(QPixmap::fromImage(logo(128))));
    QFont font("Microsoft YaHei UI");
    font.setPixelSize(14);
    app.setFont(font);
    const auto args = app.arguments();
    const bool smoke = args.contains("--smoke"), probe = args.contains("--probe");
    const bool demo = smoke || args.contains("--demo");
    const bool test = smoke || probe;
    const QString dir = test ? args.value(args.indexOf(smoke ? "--smoke" : "--probe") + 1) : QString();
    if (test) {
        if (dir.isEmpty() || !QDir().mkpath(dir))
            return 2;
        logName = dir + "/run.log";
        QFile log(logName);
        log.open(QIODevice::WriteOnly | QIODevice::Truncate);
        log.close();
        qInstallMessageHandler(logMessage);
    }
    QLocalServer server;
    if (!demo && !probe) {
        auto hash = QCryptographicHash::hash(
                        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation).toUtf8(),
                        QCryptographicHash::Sha256)
                        .toHex()
                        .left(16);
        const QString name = "DPcool.UI." + QString::fromLatin1(hash);
        QLocalSocket existing;
        existing.connectToServer(name);
        if (existing.waitForConnected(300)) {
            existing.disconnectFromServer();
            return 0;
        }
        server.setSocketOptions(QLocalServer::UserAccessOption);
        if (!server.listen(name))
            return 3;
    }
    QQuickStyle::setStyle("Basic");
    qmlRegisterType<dp::Canvas>("DPcool", 1, 0, "Lcd");
    qmlRegisterUncreatableType<dp::Studio>("DPcool", 1, 0, "Studio", "Provided by the application");
    QTemporaryDir scratch;
    Studio studio(demo, probe ? scratch.filePath("probe.json") : QString());
    const bool trayOk = !test && QSystemTrayIcon::isSystemTrayAvailable();
    studio.setTrayAvailable(trayOk);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("backend", &studio);
    engine.load(QUrl("qrc:/qml/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 4;
    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!win)
        return 5;
    auto show = [win] {
        if (win->windowState() == Qt::WindowMinimized)
            win->showNormal();
        else
            win->show();
        win->raise();
        win->requestActivate();
    };
    QObject::connect(&server, &QLocalServer::newConnection, &app, [&] {
        while (auto *peer = server.nextPendingConnection())
            peer->deleteLater();
        show();
    });
    QSystemTrayIcon tray(app.windowIcon());
    QMenu menu;
    menu.addAction("打开 DPcool", &app, show);
    menu.addSeparator();
    auto quit = [&app] { app.exit(0); };
    menu.addAction("退出 DPcool", &app, quit);
    tray.setToolTip(demo ? "DPcool · 演示模式" : "DPcool · 水冷屏控制");
    tray.setContextMenu(&menu);
    QObject::connect(&studio, &Studio::quitRequested, &app, quit);
    if (trayOk) {
        tray.show();
        QObject::connect(&tray, &QSystemTrayIcon::activated, &app, [&](QSystemTrayIcon::ActivationReason r) {
            if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick)
                show();
        });
    }
    if (test) {
        win->resize(1240, 812);
        if (QGuiApplication::platformName() == "windows")
            win->setOpacity(0);
    }
    if (!test) {
        BOOL dark = TRUE;
        DwmSetWindowAttribute(reinterpret_cast<HWND>(win->winId()), 20, &dark, sizeof(dark));
    }
    if (!args.contains("--tray") || !trayOk)
        win->show();
    studio.start();
    if (test) {
        // Both modes have isolated settings. Probe never opens a USB handle.
        QTimer::singleShot(smoke ? 450 : 6200, &app, [&] {
            if (probe) {
                auto info = Device::discover();
                QJsonObject data;
                data["devices"] = info.devices;
                data["vendorRunning"] = info.vendorRunning;
                data["source"] = studio.dataSource();
                data["independent"] = !studio.ui()["fallback"].toBool();
                data["online"] = studio.ui()["online"].toBool();
                data["gameLayouts"] = !studio.ui()["needsUpdate"].toBool() && data["online"].toBool();
                data["gameClock"] = studio.ui()["clockSupported"].toBool();
                data["service"] = studio.ui()["installed"].toBool();
                data["info"] = studio.ui()["sensorInfo"].toString();
                data["available"] = studio.stats()["available"].toInt();
                data["origins"] = QJsonArray::fromStringList(studio.stats()["origins"].toStringList());
                for (auto it = studio.readings().cbegin(); it != studio.readings().cend(); ++it)
                    data[it.key()] = it.value();
                QFile f(dir + "/probe.json");
                if (f.open(QIODevice::WriteOnly))
                    f.write(QJsonDocument(data).toJson());
            }
            if (smoke) {
                writeIcon(dir + "/dpcool.ico");
                previewSheet(dir, 0);
                previewSheet(dir, 90);
                gameSheet(dir);
            }
            if (!win->grabWindow().save(dir + "/main.png")) {
                app.exit(6);
                return;
            }
            QMetaObject::invokeMethod(win, "showGallery");
            QTimer::singleShot(250, &app, [&] {
                win->grabWindow().save(dir + "/library.png");
                QMetaObject::invokeMethod(win, "hideGallery");
                studio.choose(GameFps);
                QTimer::singleShot(180, &app, [&] {
                    win->grabWindow().save(dir + "/gaming.png");
                    studio.choose(PowerScope);
                    studio.select(0);
                    QTimer::singleShot(180, &app, [&] {
                        win->grabWindow().save(dir + "/power.png");
                        studio.choose(Glow);
                        studio.change("angle", 90);
                        win->resize(1024, 660);
                        QTimer::singleShot(180, &app, [&] {
                            win->grabWindow().save(dir + "/portrait.png");
                            studio.choose(VioletEight);
                            if (smoke) {
                                studio.configure("cycle", 7);
                                studio.push();
                            }
                            QMetaObject::invokeMethod(win, "showSettings");
                            QTimer::singleShot(260, &app, [&] {
                                win->grabWindow().save(dir + "/settings.png");
                                win->resize(1240, 812);
                                auto *panel = win->findChild<QObject *>("settingsPanel");
                                if (!panel) {
                                    app.exit(9);
                                    return;
                                }
                                panel->setProperty("tab", 1);
                                QTimer::singleShot(250, &app, [&, panel] {
                                    win->grabWindow().save(dir + "/background.png");
                                    panel->setProperty("tab", 2);
                                    QTimer::singleShot(250, &app, [&] {
                                        win->grabWindow().save(dir + "/diagnostics.png");
                                        const bool ok = !warnings && (smoke ? studio.ui()["stream"].toBool()
                                                                            : studio.ui()["online"].toBool() &&
                                                                                  !studio.readings().isEmpty());
                                        app.exit(ok ? 0 : 7);
                                    });
                                });
                            });
                        });
                    });
                });
            });
        });
    }
    return app.exec();
}
