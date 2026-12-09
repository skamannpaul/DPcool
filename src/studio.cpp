#include "studio.h"
#include "render.h"
#include "monitor.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QPainter>
#include <QSettings>
#include <QStandardPaths>
#include <QSystemTrayIcon>
#include <algorithm>

namespace dp {
namespace {
const QString runKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
QString autoCommand(bool visible) {
    return QString("\"%1\"").arg(QDir::toNativeSeparators(QCoreApplication::applicationFilePath())) +
           (visible ? "" : " --tray");
}
QJsonArray asJson(const auto &pages) {
    QJsonArray a;
    for (const Page &p : pages)
        a.append(p.json());
    return a;
}
QString longLabel(const Piece &item) {
    return item.label.isEmpty() ? findMetric(item.key)->name : item.label;
}
} // namespace
Studio::Studio(bool simulated, QString file, QObject *parent) : QObject(parent), demo(simulated), filename(file) {
    for (int i = 0; i < ThemeCount; ++i)
        drafts.append(preset(i));
    if (!demo) {
        if (filename.isEmpty())
            filename = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/studio.json";
        const auto login = QSettings(runKey, QSettings::NativeFormat).value("DPcool").toString();
        visibleAtLogin = login == autoCommand(true);
        autoStart = visibleAtLogin || login == autoCommand(false);
    }
    restore();
    undo.resize(drafts.size());
    redo.resize(drafts.size());
    selection = page().items.isEmpty()                                                                 ? -1
                : gameTheme(page().theme) && page().items.size() > 1 && page().items.first().slot == 0 ? 1
                                                                                                       : 0;
    if (demo) {
        source = "模拟数据";
        values = example(0);
        for (int i = -29; i <= 0; ++i) {
            const auto sample = example(i);
            for (auto it = sample.begin(); it != sample.end(); ++it)
                history[it.key()].append(it.value());
        }
    }
    saveWait.setSingleShot(true);
    saveWait.setInterval(350);
    connect(&saveWait, &QTimer::timeout, this, &Studio::save);
    clearMessage.setSingleShot(true);
    connect(&clearMessage, &QTimer::timeout, this, [this] {
        message.clear();
        emit noticeChanged();
    });
    clockTimer.setSingleShot(true);
    clockTimer.setTimerType(Qt::PreciseTimer);
    connect(&clockTimer, &QTimer::timeout, this, &Studio::redraw);
    redraw();
}
Studio::~Studio() {
    if (saveWait.isActive())
        save();
    usbThread.quit();
    sensorThread.quit();
    usbThread.wait();
    sensorThread.wait();
}
void Studio::start() {
    if (usbThread.isRunning() || sensorThread.isRunning())
        return;
    if (!demo) {
        diagnostic = QCoreApplication::arguments().contains("--probe");
        auto *monitor = new Monitor(diagnostic);
        framePreview = draft().needsFrames();
        monitor->setFramePreview(framePreview);
        connect(this, &Studio::previewFrames, monitor, &Monitor::setFramePreview);
        monitor->moveToThread(&sensorThread);
        connect(&sensorThread, &QThread::finished, monitor, &QObject::deleteLater);
        connect(&sensorThread, &QThread::started, monitor, &Monitor::start);
        connect(this, &Studio::command, monitor, &Monitor::request);
        connect(monitor, &Monitor::response, this, &Studio::handleReply);
        sensorThread.start();
        return;
    }
    auto *dev = new Device(true);
    dev->moveToThread(&usbThread);
    connect(&usbThread, &QThread::finished, dev, &QObject::deleteLater);
    connect(this, &Studio::scanDevice, dev, &Device::scan);
    connect(this, &Studio::openDevice, dev, &Device::open);
    connect(this, &Studio::closeDevice, dev, &Device::release);
    connect(this, &Studio::sendImage, dev, &Device::send);
    connect(dev, &Device::status, this, &Studio::connectFinished);
    connect(dev, &Device::written, this, &Studio::writeFinished);
    usbThread.start();
    connect(&refresh, &QTimer::timeout, this, [this] { receive({example(++tick), "模拟数据"}); });
    refresh.start(1000);
    stream = resume && !applied.isEmpty();
    connect(&periodic, &QTimer::timeout, this, &Studio::scanDevice);
    periodic.start(3500);
    emit scanDevice();
}
void Studio::manageService(QString action) {
    if (demo || diagnostic || serviceBusy)
        return;
    serviceBusy = true;
    serviceNote.clear();
    emit changed();
    emit command({{"op", "manage"}, {"action", action}});
}
void Studio::handleReply(const QJsonObject &r) {
    const auto op = r["op"].toString();
    const auto error = r["error"].toString();
    if (op == "manage") {
        serviceBusy = false;
        serviceNote = error.isEmpty() ? "服务操作已完成" : error;
    }
    if (op == "push") {
        inFlight = pendingPush = false;
        pending.clear();
        if (error.isEmpty() && r["stream"].toBool())
            tell("已由后台发送首帧，正在实时更新");
    }
    if (op == "scan")
        serviceNote = error.isEmpty() ? "已请求重新检测，读数将在采样后更新" : error;
    if (!error.isEmpty())
        tell(error);
    installed = r["installed"].toBool();
    serviceRunning = r["running"].toBool();
    serviceAuto = r["automatic"].toBool();
    monitorOnline = r["online"].toBool();
    present = r["present"].toBool();
    busy = r["busy"].toBool();
    linked = r["linked"].toBool();
    stream = r["stream"].toBool();
    status = r["status"].toString();
    if (!monitorOnline) {
        sensorInfo = status;
        source = installed ? "服务离线" : "等待独立采集";
        values.clear();
        origins = {};
        history.clear();
        remoteTick = -1;
        emit readingsChanged();
        sync();
        return;
    }
    gameSupport = r["gameLayouts"].toBool();
    clockSupport = r["gameClock"].toBool();
    frameStatus = r["frameStatus"].toString();
    sensorInfo = r["warning"].toString();
    if (sensorInfo.isEmpty())
        sensorInfo = r["info"].toString();
    interval = r["interval"].toInt(1000);
    resume = r["resume"].toBool(true);
    fallback = r["fallback"].toBool();
    hardwareEnabled = r["hardwareEnabled"].toBool(true);
    pumpId = r["pump"].toString();
    pumpLabels = {"自动识别"};
    pumpIds = {""};
    for (const auto &entry : r["fans"].toArray()) {
        auto fan = entry.toObject();
        pumpLabels.append(fan["name"].toString().left(38) + " · " +
                          QString::number(qRound(fan["rpm"].toDouble())) + " RPM");
        pumpIds.append(fan["id"].toString());
    }
    if (!pumpIds.contains(pumpId)) {
        pumpLabels.append("已选通道暂时不可用");
        pumpIds.append(pumpId);
    }
    if (r.contains("display")) {
        const auto display = r["display"].toObject();
        QList<Page> pages;
        for (const auto &entry : display["pages"].toArray()) {
            auto page = Page::load(entry.toObject());
            if (!page || !page->hasVisibleItems()) {
                pages.clear();
                break;
            }
            pages << *page;
        }
        if (!pages.isEmpty()) {
            applied = pages;
            sentLight = display["light"].toInt(80);
            sentPeriod = display["period"].toInt(10);
            if (op == "push")
                save();
        }
        remoteTick = -1;
    }
    const auto oldShown = shown;
    shown = qBound(0, r["shown"].toInt(), qMax(0, int(applied.size()) - 1));
    const auto stamp = r["tick"].toInteger();
    if (stamp != remoteTick) {
        remoteTick = stamp;
        Snapshot snapshot;
        snapshot.source = r["source"].toString();
        snapshot.origins = r["origins"].toObject();
        const auto data = r["values"].toObject();
        for (auto i = data.begin(); i != data.end(); ++i)
            if (findMetric(i.key()) && i.value().isDouble())
                snapshot.values.insert(i.key(), i.value().toDouble());
        receive(snapshot);
    } else if (op != "status" || (inspecting && oldShown != shown))
        redraw();
    emit changed();
}
void Studio::connectFinished(bool found, bool occupied, bool connected, const QString &text) {
    const bool diff = found != present || occupied != busy || connected != linked || text != status;
    present = found;
    busy = occupied;
    linked = connected;
    status = text;
    if (diff)
        emit changed();
    if (stream && !paused && !inFlight && !linked && present && !busy && !text.contains("失败") &&
        text != "传输中断")
        emit openDevice();
}
void Studio::receive(const Snapshot &sample) {
    values = sample.values;
    derivePower(values);
    source = sample.source;
    origins = sample.origins;
    for (const auto &m : catalog()) {
        if (!values.contains(m.key)) {
            history.remove(m.key);
            continue;
        }
        auto &h = history[m.key];
        h << values.value(m.key);
        if (h.size() > 30)
            h.removeFirst();
    }
    if (demo && stream && linked && !paused && !inFlight && applied.size() > 1 && slideTime.isValid() &&
        slideTime.elapsed() >= 1000 * sentPeriod) {
        shown = (shown + 1) % int(applied.size());
        slideTime.restart();
        emit changed();
    }
    emit readingsChanged();
    redraw();
    if (demo)
        sendFrame();
}
void Studio::sendFrame() {
    if (!stream || paused || inFlight || !linked || applied.isEmpty())
        return;
    if (!slideTime.isValid())
        slideTime.start();
    const auto &p = applied[shown];
    const auto frame = view().sameDisplay(p) ? currentImage : render(p, values, history);
    inFlight = true;
    emit sendImage(toPanel(frame, p.rotation), sentLight, ++serial);
}
QList<Page> Studio::playlist() const {
    QList<Page> out;
    if (cycle.isEmpty())
        return {draft()};
    for (int i : cycle)
        out << drafts.at(i);
    return out;
}
void Studio::push() {
    if (diagnostic || inspecting)
        return;
    if (inFlight && !pendingPush) {
        tell("设备正在刷新，请稍后再试");
        return;
    }
    if (inFlight || busy || !present || values.isEmpty()) {
        tell(busy ? "请先退出官方 DeepCool 窗口及托盘" : "设备或传感器尚未就绪");
        return;
    }
    pending = playlist();
    for (const auto &p : pending) {
        if (!demo && !gameSupport &&
            (gameTheme(p.theme) || std::any_of(p.items.cbegin(), p.items.cend(), [](const Piece &e) {
                 return e.key.startsWith("game.") || e.key == "gpu.total" || e.key == "gpu.free" ||
                        e.key == "ram.total";
             }))) {
            tell("请在设置 → 后台服务中更新服务后再推送游戏布局");
            pending.clear();
            return;
        }
        if (!demo && !clockSupport && p.hasGameClock() && p.clock.extended()) {
            tell("请在设置 → 后台服务中更新服务后再推送顶栏日期、星期或秒数");
            pending.clear();
            return;
        }
        if (!p.hasVisibleItems()) {
            tell("请为「" + p.title() + "」添加或显示至少一个组件");
            pending.clear();
            return;
        }
    }
    pendingLight = light;
    pendingPeriod = period;
    paused = false;
    const auto &p = pending.first();
    pendingPush = true;
    inFlight = true;
    emit changed();
    if (demo)
        emit sendImage(toPanel(render(p, values, history), p.rotation), pendingLight, ++serial);
    else
        emit command(
            {{"op", "push"}, {"pages", asJson(pending)}, {"light", pendingLight}, {"period", pendingPeriod}});
}
void Studio::writeFinished(quint64 id, bool ok, const QString &error) {
    if (id != serial)
        return;
    inFlight = false;
    const bool isPush = pendingPush;
    pendingPush = false;
    if (!ok) {
        pending.clear();
        tell(error);
        sync();
        return;
    }
    if (isPush) {
        applied = pending;
        pending.clear();
        shown = 0;
        sentLight = pendingLight;
        sentPeriod = pendingPeriod;
        stream = true;
        slideTime.start();
        sync(true);
        save();
        tell(demo ? "已模拟推送，未操作 USB" : "已发送首帧，正在实时更新");
    }
}
void Studio::tell(const QString &text) {
    message = text;
    clearMessage.start(4300);
    emit noticeChanged();
}
void Studio::redraw() {
    const bool wantFrames = !demo && !diagnostic && view().needsFrames();
    if (framePreview != wantFrames) {
        framePreview = wantFrames;
        emit previewFrames(wantFrames);
    }
    renderedAt = QDateTime::currentDateTime();
    if (view().hasGameClock())
        clockTimer.start(view().clock.nextDelay(renderedAt.time()));
    else
        clockTimer.stop();
    currentImage = render(view(), values, history, renderedAt);
    emit painted();
}
QImage Studio::thumb(int i) const {
    if (i < 0 || i >= drafts.size())
        return {};
    History h;
    for (int t = -25; t <= 0; t++) {
        auto ex = example(t);
        for (auto it = ex.cbegin(); it != ex.cend(); ++it)
            h[it.key()] << it.value();
    }
    auto thumb = render(drafts[i], example(0), h);
    if (thumb.width() < thumb.height()) {
        QImage landscape(320, 240, QImage::Format_RGB32);
        landscape.fill(QColor("#101118"));
        QPainter painter(&landscape);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(QRect(70, 0, 180, 240), thumb);
        painter.end();
        return landscape;
    }
    return thumb;
}
void Studio::sync(bool persist) {
    if (persist)
        saveWait.start();
    redraw();
    emit changed();
}
QVariantMap Studio::stats() const {
    QStringList nums, providers;
    int available = 0;
    for (const auto &m : catalog()) {
        if (values.contains(m.key))
            available++;
        providers << (demo ? "模拟数据" : origins[m.key].toString("未读取"));
        nums << (values.contains(m.key) ? format(m, values) + m.unit : "—");
    }
    return {{"source", source}, {"origins", providers}, {"numbers", nums}, {"available", available}};
}
QVariantMap Studio::ui() const {
    const auto &p = view();
    const int idx = inspecting ? -1 : selection;
    const Piece e = p.items.value(idx, Piece{"cpu.temp", Headline, {0, 0, 36, 18}, {}, {}});
    QStringList metrics, labels, keys, styles;
    QVariantList hidden, locks;
    bool canArrange = false;
    const auto pages = playlist();
    const bool samePages = std::equal(pages.cbegin(), pages.cend(), applied.cbegin(), applied.cend(),
                                      [](const Page &a, const Page &b) { return a.sameDisplay(b); });
    QString emptyPage;
    for (const auto &item : pages)
        if (!item.hasVisibleItems()) {
            emptyPage = item.title();
            break;
        }
    int mi = 0;
    for (const auto &m : catalog()) {
        if (m.key == e.key)
            mi = int(metrics.size());
        metrics << m.name;
    }
    for (const auto &item : p.items) {
        labels << longLabel(item);
        hidden << item.hidden;
        locks << item.locked;
        canArrange |= !item.hidden && !item.locked;
        keys << item.key;
        styles << styleNames().at(item.style);
    }
    QStringList pageLabels, names, counts;
    for (const auto &q : applied)
        pageLabels << q.title();
    for (const auto &q : drafts) {
        names << q.title();
        counts << QString::number(q.items.size());
    }
    QVariantList favIds, playIds, library;
    for (int n : favorites)
        favIds << n;
    for (int n : cycle)
        playIds << n;
    for (int i = GameVram; i < ThemeCount; ++i)
        library << i;
    for (int i = VioletEight; i < drafts.size(); ++i)
        if (!gameTheme(i))
            library << i;
    const int lastSlot = gameTheme(p.theme) ? int(preset(p.theme, p.rotation).items.size()) - 1 : -1;
    int corner = -1, cornerMetric = -1;
    for (int i = 0; lastSlot >= 0 && i < p.items.size(); ++i) {
        if (p.items[i].slot == lastSlot && !p.items[i].hidden) {
            corner = i;
            cornerMetric = metrics.indexOf(findMetric(p.items[i].key)->name);
            break;
        }
    }
    for (int i = 0; i < VioletEight; ++i)
        library << i;
    return {{"theme", p.theme},
            {"game", gameTheme(p.theme)},
            {"gameIds", QVariantList{int(GameVram), int(GameFps), int(GameHardware)}},
            {"night", p.night},
            {"vramAlert", p.vramAlert},
            {"hasGameClock", p.hasGameClock()},
            {"clockSelected", gameTheme(p.theme) && e.isGameClock()},
            {"clockDate", p.clock.date},
            {"clockWeekday", p.clock.weekday},
            {"clockSeconds", p.clock.seconds},
            {"clockYear", p.clock.year},
            {"clockSupported", demo || (monitorOnline && clockSupport)},
            {"clockUpdate", !demo && monitorOnline && gameSupport && !clockSupport &&
                                p.hasGameClock() && p.clock.extended()},
            {"corner", corner},
            {"cornerMetric", cornerMetric},
            {"needsFrames", p.needsFrames()},
            {"frameStatus", demo                    ? "模拟数据"
                            : !monitorOnline        ? status
                            : !gameSupport          ? "请到设置中更新后台服务"
                            : frameStatus.isEmpty() ? QString("等待 DirectX 画面")
                                                    : frameStatus},
            {"needsUpdate", !demo && monitorOnline && !gameSupport},
            {"active", active},
            {"themes", names},
            {"counts", counts},
            {"library", library},
            {"fav", favIds},
            {"playIds", playIds},
            {"builtins", int(ThemeCount)},
            {"custom", active >= ThemeCount},
            {"power", powerKey(e.key)},
            {"tint", e.limits.enabled},
            {"mid", e.limits.mid},
            {"high", e.limits.high},
            {"peak", e.limits.peak},
            {"styleNames", styleNames()},
            {"index", idx},
            {"width", p.size().width()},
            {"height", p.size().height()},
            {"angle", p.rotation},
            {"labels", labels},
            {"hidden", hidden},
            {"locks", locks},
            {"itemLocked", e.locked},
            {"itemHidden", e.hidden},
            {"canArrange", canArrange},
            {"emptyPage", emptyPage},
            {"maxPieces", maxPieces},
            {"styles", styles},
            {"keys", keys},
            {"metrics", metrics},
            {"metric", mi},
            {"style", e.style},
            {"x", e.box.x()},
            {"y", e.box.y()},
            {"w", e.box.width()},
            {"h", e.box.height()},
            {"label", e.label},
            {"accent", e.accent.isValid() ? e.accent.name() : QString()},
            {"snap", snap},
            {"inspecting", inspecting},
            {"canUndo", !undo[active].isEmpty()},
            {"canRedo", !redo[active].isEmpty()},
            {"status", status},
            {"present", present},
            {"busy", busy},
            {"linked", linked},
            {"demo", demo},
            {"stream", stream && linked && !paused},
            {"hasApplied", !applied.isEmpty()},
            {"sending", pendingPush},
            {"dirty", !samePages || sentLight != light || (!cycle.isEmpty() && period != sentPeriod)},
            {"light", light},
            {"period", period},
            {"cycle", !cycle.isEmpty()},
            {"onScreen", pageLabels.value(shown)},
            {"online", monitorOnline},
            {"installed", installed},
            {"serviceRunning", serviceRunning},
            {"serviceAuto", serviceAuto},
            {"serviceBusy", serviceBusy},
            {"serviceNote", serviceNote},
            {"diagnostic", diagnostic},
            {"fallback", fallback},
            {"interval", interval},
            {"pumpLabels", pumpLabels},
            {"pumpIndex", pumpIds.indexOf(pumpId)},
            {"sensorInfo", sensorInfo},
            {"hardwareEnabled", hardwareEnabled},
            {"visibleAtLogin", visibleAtLogin},
            {"autoStart", autoStart},
            {"tray", tray},
            {"trayAvailable", trayAvailable},
            {"resume", resume}};
}
void Studio::select(int idx) {
    if (inspecting || prior)
        return;
    selection = (idx >= 0 && idx < page().items.size()) ? idx : -1;
    emit changed();
    emit painted();
}
void Studio::choose(int t) {
    if (t < 0 || t >= drafts.size())
        return;
    if (prior)
        endDrag();
    inspecting = false;
    active = t;
    selection = page().items.isEmpty()                                                                 ? -1
                : gameTheme(page().theme) && page().items.size() > 1 && page().items.first().slot == 0 ? 1
                                                                                                       : 0;
    sync(true);
}
bool Studio::copyTheme(QString name) {
    if (inspecting || prior)
        return false;
    name = name.simplified().left(24);
    if (name.isEmpty() ||
        std::any_of(drafts.cbegin(), drafts.cend(), [&](const Page &p) { return p.title() == name; })) {
        tell("请使用非空且不重复的主题名称");
        return false;
    }
    Page p = draft();
    p.name = name;
    drafts << p;
    undo.resize(drafts.size());
    redo.resize(drafts.size());
    choose(int(drafts.size()) - 1);
    emit thumbnailsChanged();
    save();
    tell(demo ? "已复制到演示主题库" : "已另存到我的主题");
    return true;
}
bool Studio::renameTheme(QString name) {
    if (active < ThemeCount || inspecting || prior)
        return false;
    name = name.simplified().left(24);
    if (name == page().name)
        return true;
    if (name.isEmpty() ||
        std::any_of(drafts.cbegin(), drafts.cend(), [&](const Page &p) { return p.title() == name; }))
        return false;
    page().name = name;
    for (auto &item : undo[active])
        item.page.name = name;
    for (auto &item : redo[active])
        item.page.name = name;
    sync(true);
    return true;
}
void Studio::removeCustom() {
    if (active < ThemeCount || inspecting || prior)
        return;
    for (auto list : {&cycle, &favorites}) {
        list->removeAll(active);
        for (int &n : *list)
            if (n > active)
                --n;
    }
    drafts.removeAt(active);
    undo.removeAt(active);
    redo.removeAt(active);
    choose(VioletEight);
    emit thumbnailsChanged();
    save();
}
void Studio::favorite(int id) {
    if (id < 0 || id >= drafts.size())
        return;
    if (!favorites.removeOne(id))
        favorites << id;
    sync(true);
}
void Studio::rotatePage(int id) {
    if (id < 0 || id >= drafts.size())
        return;
    if (!cycle.removeOne(id))
        cycle << id;
    sync(true);
}
void Studio::remember(Edit before) {
    undo[active] << before;
    if (undo[active].size() > 60)
        undo[active].removeFirst();
    redo[active].clear();
}
void Studio::edit(Page next, int idx) {
    if (inspecting || page() == next)
        return;
    remember({page(), selection});
    page() = next;
    selection = idx;
    sync(true);
}
void Studio::beginDrag() {
    if (!prior && selectionCanDrag())
        prior = Edit{page(), selection};
}
void Studio::drag(QRect box) {
    if (!prior || !selectionCanDrag())
        return;
    page().items[selection].box = bounded(box, page().size());
    sync();
}
void Studio::endDrag(bool cancel) {
    if (!prior)
        return;
    Edit before = *prior;
    prior.reset();
    if (cancel) {
        page() = before.page;
        selection = before.selected;
        sync();
        return;
    }
    if (before.page != page()) {
        remember(before);
        sync(true);
    }
}
void Studio::change(QString key, QVariant arg) {
    if (inspecting || prior)
        return;
    Page next = page();
    int value = arg.toInt();
    if (key == "night" && gameTheme(next.theme))
        next.night = arg.toBool();
    else if (key == "vramAlert" && gameTheme(next.theme))
        next.vramAlert = qBound(50, value, 100);
    else if (key == "clockDate" && next.hasGameClock())
        next.clock.date = arg.toBool();
    else if (key == "clockWeekday" && next.hasGameClock())
        next.clock.weekday = arg.toBool();
    else if (key == "clockSeconds" && next.hasGameClock())
        next.clock.seconds = arg.toBool();
    else if (key == "clockYear" && next.hasGameClock())
        next.clock.year = arg.toBool();
    else if (key == "angle" && value >= 0 && value <= 270 && !(value % 90)) {
        QSize old = next.size();
        next.rotation = value;
        if (old != next.size()) {
            if (page().items == preset(page().theme, page().rotation).items) {
                // Only the template geometry changes. All per-page settings survive rotation.
                next.items = preset(page().theme, value).items;
            } else
                for (auto &e : next.items) {
                    double sx = double(next.size().width()) / old.width(), sy = 1. / sx;
                    auto b = e.box;
                    e.box = bounded(
                        {qRound(b.x() * sx), qRound(b.y() * sy), qRound(b.width() * sx), qRound(b.height() * sy)},
                        next.size());
                }
        }
    } else if (selection >= 0 && selection < next.items.size()) {
        auto &e = next.items[selection];
        if (e.locked)
            return;
        auto &b = e.box;
        if (key == "metric" && value >= 0 && value < catalog().size() && e.key != catalog()[value].key) {
            e.key = catalog()[value].key;
            e.limits = limitsFor(e.key);
        }
        if (powerKey(e.key)) {
            if (key == "tint")
                e.limits.enabled = arg.toBool();
            if (key == "mid")
                e.limits.mid = qBound(1, value, e.limits.high - 1);
            if (key == "high")
                e.limits.high = qBound(e.limits.mid + 1, value, e.limits.peak - 1);
            if (key == "peak")
                e.limits.peak = qBound(e.limits.high + 1, value, 9999);
        }
        if (key == "style" && value >= 0 && value < StyleCount)
            e.style = value;
        if (key == "accent")
            e.accent = arg.toString().isEmpty() ? QColor() : QColor(arg.toString());
        if (key == "label")
            e.label = arg.toString().left(20);
        if (key == "x")
            b.moveLeft(value);
        if (key == "y")
            b.moveTop(value);
        if (key == "w")
            b.setWidth(qBound(minW, value, next.size().width() - b.left()));
        if (key == "h")
            b.setHeight(qBound(minH, value, next.size().height() - b.top()));
        b = bounded(b, next.size());
    }
    edit(next, selection);
}
void Studio::setLabel(QString text) {
    change("label", text);
}
void Studio::action(QString op) {
    if (op == "quit") {
        emit quitRequested();
        return;
    }
    if (!demo && (op == "connect" || op == "disconnect" || op == "scan")) {
        if (!diagnostic || op == "scan")
            emit command({{"op", op}});
        return;
    }
    if (op == "connect") {
        paused = false;
        emit openDevice();
        return;
    }
    if (op == "disconnect") {
        paused = true;
        stream = false;
        ++serial;
        inFlight = false;
        pendingPush = false;
        pending.clear();
        emit closeDevice();
        emit changed();
        return;
    }
    if (op == "inspect" || op == "draft") {
        if (prior)
            endDrag();
        inspecting = op == "inspect" && !applied.isEmpty();
        sync();
        return;
    }
    if (inspecting || prior)
        return;
    if (op == "undo" || op == "redo") {
        auto &from = op == "undo" ? undo[active] : redo[active];
        auto &to = op == "undo" ? redo[active] : undo[active];
        if (from.isEmpty())
            return;
        to << Edit{page(), selection};
        auto old = from.takeLast();
        page() = old.page;
        selection = old.selected;
        sync(true);
        return;
    }
    if (op == "reset") {
        Page fresh = preset(page().theme, page().rotation);
        fresh.name = page().name;
        edit(fresh, 0);
        return;
    }
    if (op == "arrange") {
        Page p = page();
        if (!p.arrange())
            tell("没有足够的可用空间，请先解锁或隐藏部分组件");
        else
            edit(p, selection);
        return;
    }
    layerAction(selection, op);
}

void Studio::moveLayer(int from, int to) {
    if (inspecting || prior || from == to || from < 0 || to < 0 || from >= page().items.size() ||
        to >= page().items.size() || page().items.at(from).locked)
        return;
    Page p = page();
    p.items.move(from, to);
    edit(p, to);
}

void Studio::layerAction(int index, QString op) {
    if (inspecting || prior)
        return;
    Page p = page();
    if (op != "add" && (index < 0 || index >= p.items.size()))
        return;
    if (op == "up" || op == "down") {
        moveLayer(index, index + (op == "up" ? 1 : -1));
        return;
    }
    if (op == "add" || op == "duplicate") {
        if (p.items.size() >= maxPieces) {
            tell("每页最多 32 个组件");
            return;
        }
        Piece e{
            "cpu.power", Number, {(p.size().width() - 116) / 2, (p.size().height() - 56) / 2, 116, 56}, {}, {}};
        if (op == "duplicate") {
            e = p.items.at(index);
            e.locked = e.hidden = false;
            e.box = bounded(e.box.translated(e.box.right() + 9 >= p.size().width() ? -8 : 8,
                                             e.box.bottom() + 9 >= p.size().height() ? -8 : 8),
                            p.size());
        }
        index = int(p.items.size());
        p.items << e;
    } else if (op == "lock") {
        p.items[index].locked = !p.items.at(index).locked;
    } else if (op == "visibility") {
        p.items[index].hidden = !p.items.at(index).hidden;
    } else if (op == "remove") {
        if (p.items.at(index).locked) {
            tell("组件已锁定，请先解锁");
            return;
        }
        p.items.removeAt(index);
        if (selection == index)
            index = qMin(index, int(p.items.size()) - 1);
        else
            index = selection - (selection > index ? 1 : 0);
    } else
        return;
    edit(p, index);
}

void Studio::configure(QString field, QVariant value) {
    const bool flag = value.toBool();
    if (!demo && (field == "resume" || field == "interval" || field == "fallback" || field == "hardwareEnabled" ||
                  field == "pump")) {
        if (diagnostic || !monitorOnline)
            return;
        if (field == "pump")
            value = pumpIds.value(value.toInt());
        emit command({{"op", "prefs"}, {field, QJsonValue::fromVariant(value)}});
        return;
    }
    if (field == "autoStart" || (field == "visibleAtLogin" && autoStart)) {
        if (demo || diagnostic) {
            tell("演示或诊断模式不会写入开机启动项");
            return;
        }
        QSettings r(runKey, QSettings::NativeFormat);
        const bool start = field == "autoStart" ? flag : autoStart;
        bool visible = field == "visibleAtLogin" ? flag : visibleAtLogin;
        if (start)
            r.setValue("DPcool", autoCommand(visible));
        else
            r.remove("DPcool");
        r.sync();
        const auto login = r.value("DPcool").toString();
        visibleAtLogin = login == autoCommand(true);
        autoStart = visibleAtLogin || login == autoCommand(false);
        if (r.status() != QSettings::NoError || autoStart != start || (start && visibleAtLogin != visible))
            tell("无法修改当前用户的启动项");
    }
    if (field == "snap")
        snap = flag;
    if (field == "tray")
        tray = flag;
    if (field == "resume")
        resume = flag;
    if (field == "light")
        light = qBound(10, value.toInt(), 100);
    if (field == "period")
        period = qBound(5, value.toInt(), 300);
    if (field == "cycle") {
        cycle.clear();
        if (flag) {
            cycle << active;
            cycle << (active == Glow ? VioletEight : Glow);
        }
    }
    sync(true);
}
void Studio::save() {
    saveWait.stop();
    emit thumbnailsChanged();
    if (filename.isEmpty())
        return;
    if (backupV1) {
        auto oldFile = filename + ".v1.bak";
        if (!QFile::exists(oldFile) && !QFile::copy(filename, oldFile)) {
            tell("未能备份旧布局，已保留原文件");
            return;
        }
        backupV1 = false;
    }
    QJsonArray selectedPages, starred;
    for (int n : cycle)
        selectedPages.append(n);
    for (int n : favorites)
        starred.append(n);
    QJsonObject obj{{"version", 2},
                    {"favorites", starred},
                    {"active", active},
                    {"drafts", asJson(drafts)},
                    {"applied", asJson(applied)},
                    {"brightness", light},
                    {"sentLight", sentLight},
                    {"snap", snap},
                    {"tray", tray},
                    {"resume", resume},
                    {"cycle", selectedPages},
                    {"period", period},
                    {"sentPeriod", sentPeriod}};
    QDir().mkpath(QFileInfo(filename).absolutePath());
    QSaveFile file(filename);
    auto bytes = QJsonDocument(obj).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        tell("配置保存失败，请检查目录权限");
}
void Studio::restore() {
    if (filename.isEmpty())
        return;
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 16 * 1024 * 1024)
        return;
    auto o = QJsonDocument::fromJson(file.readAll()).object();
    int version = o["version"].toInt();
    if (version != 1 && version != 2)
        return;
    backupV1 = version == 1;
    auto a = o["drafts"].toArray();
    QHash<int, int> restored;
    for (int i = 0; i < a.size(); ++i) {
        auto parsed = Page::load(a[i].toObject());
        if (!parsed)
            continue;
        if (parsed->name.isEmpty()) {
            if (i == parsed->theme) {
                // Upgrade untouched factory drafts only. Never change a saved display or a custom layout.
                if (gameTheme(i) && !a[i].toObject().contains("gameClock")) {
                    const auto fresh = preset(i, parsed->rotation);
                    auto legacy = fresh;
                    legacy.clock = {};
                    if (*parsed == legacy)
                        parsed->clock = fresh.clock;
                }
                drafts[i] = *parsed;
                restored[i] = i;
            }
        } else if (version == 2) {
            restored[i] = int(drafts.size());
            drafts.append(*parsed);
        }
    }
    const auto list = o["applied"].toArray();
    if (list.size() <= 4096)
        for (auto v : list) {
            auto p = Page::load(v.toObject());
            if (!p || !p->hasVisibleItems()) {
                applied.clear();
                break;
            }
            applied << *p;
        }
    active = restored.value(o["active"].toInt(-1), VioletEight);
    light = qBound(10, o["brightness"].toInt(80), 100);
    sentLight = qBound(10, o["sentLight"].toInt(80), 100);
    snap = o["snap"].toBool();
    tray = o["tray"].toBool(true);
    resume = o["resume"].toBool(true);
    if (version == 1) {
        for (int i = 0; i < 3; ++i)
            if (o["cycle"].toInt() & (1 << i))
                cycle << i;
    } else {
        auto readIds = [&](const QJsonArray &a, QList<int> &ids) {
            for (const auto &id : a) {
                int n = restored.value(id.toInt(-1), -1);
                if (n >= 0 && !ids.contains(n))
                    ids << n;
            }
        };
        readIds(o["cycle"].toArray(), cycle);
        readIds(o["favorites"].toArray(), favorites);
    }
    period = qBound(5, o["period"].toInt(10), 300);
    sentPeriod = qBound(5, o["sentPeriod"].toInt(10), 300);
}
} // namespace dp
