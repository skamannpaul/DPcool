#include "device.h"
#include "render.h"
#include "frames.h"
#include <algorithm>
#include "sensors.h"
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUuid>
#include <memory>
#include <cstring>

namespace dp {
namespace {
constexpr int maxRequest = 2 * 1024 * 1024;
struct Display {
    QList<Page> pages;
    int light = 80, period = 10;
    bool load(const QJsonObject &o) {
        auto a = o["pages"].toArray();
        if (a.isEmpty() || a.size() > 256)
            return false;
        for (const auto &v : a) {
            const auto p = Page::load(v.toObject());
            if (!p || !p->hasVisibleItems())
                return false;
            pages.append(*p);
        }
        light = qBound(10, o["light"].toInt(80), 100);
        period = qBound(5, o["period"].toInt(10), 300);
        return true;
    }
    QJsonObject json() const {
        QJsonArray a;
        for (const auto &p : pages)
            a.append(p.json());
        return {{"pages", a}, {"light", light}, {"period", period}};
    }
};

// All calls run on the same native thread. The managed host owns the pipe,
// sensor worker and service lifecycle, and never hands raw USB data to clients.
class Runtime {
    Device device;
    Sensors sensors;
    FrameSampler game;
    QElapsedTimer previewLease, focusLease;
    quint32 foreground = 0;
    QString frameStatus;
    Display active;
    Values values;
    History history;
    QJsonObject origins, hardware;
    QString file, info, note, status = "正在检测", source, pump;
    QString revision = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QElapsedTimer slide, scan;
    bool mock, readOnly, linked = false, found = false, busy = false;
    bool enabled = false, resume = true, fallback = false, stopped = false, hardwareEnabled = true;
    int shown = 0, interval = 1000;
    qint64 frame = 0, sampleId = 0;
    QDateTime lastSent;
    bool lastOk = false;
    QString lastError;
    void preferences(const QJsonObject &o) {
        resume = o["resume"].toBool(resume);
        fallback = o["fallback"].toBool(fallback);
        hardwareEnabled = o["hardwareEnabled"].toBool(hardwareEnabled);
        const int ms = o["interval"].toInt(interval);
        if (ms == 500 || ms == 1000 || ms == 2000 || ms == 5000)
            interval = ms;
        if (o["pump"].isString())
            pump = o["pump"].toString().left(160);
    }
    QJsonObject prefs() const {
        return {{"resume", resume},
                {"hardwareEnabled", hardwareEnabled},
                {"interval", interval},
                {"fallback", fallback},
                {"pump", pump}};
    }
    void save() {
        if (file.isEmpty() || readOnly)
            return;
        QJsonObject o = prefs();
        o["display"] = active.json();
        o["stopped"] = stopped;
        o["version"] = 1;
        QSaveFile out(file);
        const auto bytes = QJsonDocument(o).toJson(QJsonDocument::Compact);
        if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit())
            note = "后台配置保存失败，重启后可能无法恢复";
        else
            note.clear();
    }
    void restore() {
        if (readOnly || file.isEmpty())
            return;
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly) || f.size() > maxRequest * 2)
            return;
        auto obj = QJsonDocument::fromJson(f.readAll()).object();
        if (obj["version"].toInt() != 1)
            return;
        preferences(obj);
        stopped = obj["stopped"].toBool();
        Display next;
        if (next.load(obj["display"].toObject())) {
            active = next;
            enabled = resume && !stopped;
        }
    }
    bool send(const Display &display, int index, const QDateTime &now) {
        if (readOnly || index < 0 || index >= display.pages.size() || values.isEmpty())
            return false;
        const auto &p = display.pages.at(index);
        auto image = toPanel(render(p, values, history, now), p.rotation);
        lastOk = false;
        lastError.clear();
        device.send(image, display.light, frame + 1);
        if (lastOk) {
            lastSent = now;
            ++frame;
        }
        return lastOk;
    }
    void sample(const QJsonObject &input) {
        hardware = hardwareEnabled ? input : QJsonObject();
        ++sampleId;
        if (mock) {
            values = example(int(sampleId));
            source = "服务模拟";
        } else {
            auto snap = sensors.collect(hardware, fallback, pump);
            values = snap.values;
            source = snap.source;
            origins = snap.origins;
            const bool preview = previewLease.isValid() && previewLease.elapsed() < 3500;
            const bool sent = enabled && std::any_of(active.pages.cbegin(), active.pages.cend(),
                                                     [](const Page &p) { return p.needsFrames(); });
            const bool focus = focusLease.isValid() && focusLease.elapsed() < 3500;
            const auto stats = game.sample(!readOnly && (preview || sent), focus ? foreground : 0, frameStatus);
            for (auto it = stats.cbegin(); it != stats.cend(); ++it) {
                values[it.key()] = it.value();
                origins[it.key()] = frameStatus;
            }
        }
        info = hardware["info"].toString();
        for (const auto &m : catalog()) {
            if (!values.contains(m.key)) {
                history.remove(m.key);
                continue;
            }
            auto &h = history[m.key];
            h.append(values[m.key]);
            if (h.size() > 30)
                h.removeFirst();
        }
        const bool scanNow = !scan.isValid() || scan.elapsed() >= 3500;
        if (scanNow) {
            scan.start();
            device.scan();
        }
        if (!enabled || readOnly || active.pages.isEmpty() || busy || !found)
            return;
        if (!linked && !scanNow && (frame > 0 || slide.isValid()))
            return;
        const bool nextPage =
            slide.isValid() && active.pages.size() > 1 && slide.elapsed() >= active.period * 1000;
        const int index = nextPage ? (shown + 1) % int(active.pages.size()) : shown;
        const auto now = QDateTime::currentDateTime();
        const auto &page = active.pages.at(index);
        // A clock-only frame may already have gone out at this second boundary.
        if (!nextPage && lastOk && linked && interval >= 1000 && page.clock.seconds && page.hasGameClock() &&
            lastSent.toSecsSinceEpoch() == now.toSecsSinceEpoch())
            return;
        if (send(active, index, now)) {
            if (!slide.isValid() || nextPage)
                slide.start();
            shown = index;
        } else if (!slide.isValid())
            slide.start();
    }

  public:
    // Called only on the host's main thread. Never take a sensor sample, advance the
    // playlist or reopen the device for a clock update.
    int clockDelay() {
        if (!enabled || readOnly || !linked || busy || !found || !lastOk || active.pages.isEmpty())
            return 0;
        const auto &page = active.pages.at(shown);
        if (!page.hasGameClock())
            return 0;
        const auto now = QDateTime::currentDateTime();
        const auto t = now.time(), prior = lastSent.time();
        const bool changed = now.date() != lastSent.date() || t.hour() != prior.hour() ||
                             t.minute() != prior.minute() || (page.clock.seconds && t.second() != prior.second());
        if (changed && !send(active, shown, now))
            return 0;
        return page.clock.nextDelay(t);
    }
    Runtime(int mode, const QString &path) : device(mode == 2), file(path), mock(mode == 2), readOnly(mode == 1) {
        QObject::connect(&device, &Device::status, &device,
                         [this](bool present, bool occupied, bool connected, const QString &text) {
                             found = present;
                             busy = occupied;
                             linked = connected;
                             status = text;
                         });
        QObject::connect(&device, &Device::written, &device, [this](quint64, bool ok, const QString &err) {
            lastOk = ok;
            lastError = err;
        });
        restore();
        device.scan();
        scan.start();
    }
    QJsonObject exchange(const QJsonObject &request, bool internal) {
        const auto op = request["op"].toString();
        QString error;
        if (internal) {
            sample(request);
            return {{"interval", interval}, {"read", hardwareEnabled ? 1 : 0}};
        }
        if (op == "status") {
            // An editor preview expires automatically. An applied page keeps its own capture alive.
            if (!readOnly && request["previewFrames"].toBool())
                previewLease.start();
            if (!readOnly && request.contains("foreground")) {
                foreground = quint32(request["foreground"].toInteger());
                focusLease.start();
            }
        } else if (op == "scan") {
            device.scan();
        } else if (readOnly) {
            error = "诊断模式禁止写入";
        } else if (op == "connect") {
            device.open();
            if (!linked)
                error = status;
        } else if (op == "disconnect") {
            enabled = false;
            stopped = true;
            device.release();
            save();
        } else if (op == "prefs") {
            preferences(request);
            save();
        } else if (op == "push") {
            Display next;
            if (!next.load(request))
                error = "页面布局无效、没有可见组件或轮播超过 256 页";
            else if (values.isEmpty())
                error = "传感器尚未就绪";
            else if (!send(next, 0, QDateTime::currentDateTime()))
                error = lastError.isEmpty() ? "未能发送首帧" : lastError;
            else {
                active = next;
                shown = 0;
                enabled = true;
                stopped = false;
                slide.start();
                revision = QUuid::createUuid().toString(QUuid::WithoutBraces);
                save();
            }
        } else {
            error = "不支持的后台命令";
        }
        auto result = prefs();
        QJsonObject readings;
        for (auto it = values.cbegin(); it != values.cend(); ++it)
            readings[it.key()] = it.value();
        result["values"] = readings;
        result["origins"] = origins;
        result["source"] = source;
        result["gameLayouts"] = true;
        result["gameClock"] = true;
        result["frameStatus"] = frameStatus;
        result["info"] = info;
        result["fans"] = hardware["fans"].toArray();
        result["privileged"] = hardware["privileged"].toBool();
        result["present"] = found;
        result["busy"] = busy;
        result["linked"] = linked;
        result["stream"] = enabled && linked;
        result["status"] = status;
        result["shown"] = shown;
        result["revision"] = revision;
        result["tick"] = sampleId;
        result["frames"] = frame;
        result["error"] = error;
        result["warning"] = note;
        result["version"] = 1;
        if (request["revision"].toString() != revision)
            result["display"] = active.json();
        return result;
    }
};

std::unique_ptr<QGuiApplication> app;
std::unique_ptr<Runtime> engine;
} // namespace
} // namespace dp

extern "C" __declspec(dllexport) int dpStart(int mode, const wchar_t *path) {
    if (dp::app || mode < 0 || mode > 2)
        return 0;
    static int argc = 3;
    static char name[] = "DPcoolService", platform[] = "-platform", offscreen[] = "offscreen";
    static char *argv[] = {name, platform, offscreen, nullptr};
    qputenv("QT_QPA_FONTDIR", qgetenv("WINDIR") + "/Fonts");
    dp::app = std::make_unique<QGuiApplication>(argc, argv);
    dp::engine = std::make_unique<dp::Runtime>(mode, QString::fromWCharArray(path));
    return 1;
}

extern "C" __declspec(dllexport) int dpExchange(const char *input, int length, int internal, char *output,
                                                int capacity, int *action) {
    *action = 0;
    if (!dp::engine || !input || !output || length < 2 || length > dp::maxRequest)
        return -1;
    const auto doc = QJsonDocument::fromJson(QByteArray::fromRawData(input, length));
    if (!doc.isObject())
        return -1;
    QCoreApplication::processEvents();
    auto command = doc.object();
    if (!internal && command["op"].toString() == "scan")
        *action = 1;
    if (!internal && command["op"].toString() == "finishLocal") {
        *action = 2;
        command["op"] = "status";
    }
    auto result = QJsonDocument(dp::engine->exchange(command, internal != 0)).toJson(QJsonDocument::Compact);
    if (result.size() > capacity)
        return -1;
    std::memcpy(output, result.constData(), size_t(result.size()));
    return int(result.size());
}

extern "C" __declspec(dllexport) int dpClockDelay() {
    return dp::engine ? dp::engine->clockDelay() : 0;
}

extern "C" __declspec(dllexport) void dpStop() {
    dp::engine.reset();
    dp::app.reset();
}
