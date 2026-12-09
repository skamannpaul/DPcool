#include "frames.h"
#include <QFileInfo>
#include <QSet>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <vector>
#include <cmath>
#include <numeric>
#include <mutex>
#include <thread>
#include <windows.h>
#include <evntrace.h>
#include <evntcons.h>

namespace dp {
void FrameWindow::record(qint64 us) {
    if (!stamps.empty()) {
        if (us <= stamps.back())
            return;
        if (us - stamps.back() > 1000000)
            stamps.clear();
    }
    stamps.push_back(us);
    while (stamps.size() > 10001 || stamps.front() < us - 10000000)
        stamps.pop_front();
}
bool FrameWindow::stale(qint64 now) const {
    // Real-time ETW buffers may be delivered one flush cycle after Present.
    return stamps.empty() || now - stamps.back() > 2200000;
}
int FrameWindow::recentCount() const {
    if (stamps.empty())
        return 0;
    const auto first = std::lower_bound(stamps.begin(), stamps.end(), stamps.back() - 1000000);
    return int(stamps.end() - first);
}
Values FrameWindow::readings(qint64 now) const {
    if (stale(now))
        return {};
    const int n = recentCount() - 1;
    if (n < 3)
        return {};
    const auto span = stamps.back() - stamps[stamps.size() - 1 - n];
    if (span < 150000)
        return {};
    Values v{{"game.fps", n * 1000000. / span}, {"game.ms", span / (n * 1000.)}};
    if (stamps.size() >= 101) {
        std::vector<qint64> intervals(stamps.size() - 1);
        std::transform(stamps.begin() + 1, stamps.end(), stamps.begin(), intervals.begin(), std::minus<qint64>{});
        const auto count = (intervals.size() + 99) / 100;
        auto end = intervals.begin() + count;
        std::nth_element(intervals.begin(), end, intervals.end(), std::greater<qint64>{});
        v["game.low"] = double(count) * 1000000. / std::accumulate(intervals.begin(), end, qint64(0));
    }
    return v;
}

namespace {
// Event IDs and payloads are from the installed Microsoft-Windows-DXGI and D3D9 manifests.
constexpr GUID dxgi = {0xca11c036, 0x0102, 0x4a2d, {0xa6, 0xad, 0xf0, 0x3c, 0xfe, 0xd5, 0xd3, 0xc9}};
constexpr GUID d3d9 = {0x783aca0a, 0x790e, 0x4d7f, {0x84, 0x51, 0xaa, 0x85, 0x05, 0x11, 0xc6, 0xb9}};
constexpr wchar_t logger[] = L"DPcool.GameFrames";
qint64 qpcUs(qint64 t) {
    static const auto hz = []() {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return f.QuadPart;
    }();
    return t / hz * 1000000 + t % hz * 1000000 / hz;
}
qint64 nowUs() {
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    return qpcUs(t.QuadPart);
}
QString processName(DWORD pid) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process)
        return {};
    wchar_t path[1024];
    DWORD size = DWORD(std::size(path));
    const bool ok = QueryFullProcessImageNameW(process, 0, path, &size) != FALSE;
    CloseHandle(process);
    if (!ok)
        return {};
    auto name = QFileInfo(QString::fromWCharArray(path, int(size))).fileName();
    static const QSet<QString> ignored = {"dwm.exe",
                                          "explorer.exe",
                                          "shellexperiencehost.exe",
                                          "startmenuexperiencehost.exe",
                                          "searchhost.exe",
                                          "dpcool.exe",
                                          "dpcoolservice.exe",
                                          "applicationframehost.exe",
                                          "textinputhost.exe",
                                          "msedge.exe",
                                          "msedgewebview2.exe",
                                          "firefox.exe",
                                          "chrome.exe",
                                          "wallpaper32.exe",
                                          "wallpaper64.exe",
                                          "steamwebhelper.exe",
                                          "gamebar.exe",
                                          "nvidia overlay.exe",
                                          "discord.exe",
                                          "systemsettings.exe"};
    return ignored.contains(name.toLower()) ? QString() : name;
}
} // namespace

struct FrameSampler::Session {
    struct Properties {
        EVENT_TRACE_PROPERTIES props{};
        wchar_t name[128]{};
    } properties;
    struct Start {
        quint64 chain;
        qint64 us;
        USHORT stop;
        bool modern;
    };
    struct Stream {
        QString name;
        FrameWindow window;
        qint64 lastSeen = 0;
    };
    QHash<quint64, Start> pending; // Accessed only from ProcessTrace.
    QHash<std::pair<DWORD, quint64>, Stream> streams;
    std::mutex lock;
    TRACEHANDLE control = 0, consumer = INVALID_PROCESSTRACE_HANDLE;
    std::thread worker;
    std::atomic_bool ended = false;
    ULONG start() {
        auto &p = properties.props;
        p.Wnode.BufferSize = sizeof(properties);
        p.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
        p.Wnode.ClientContext = 1; // QPC
        p.LoggerNameOffset = offsetof(Properties, name);
        p.LogFileMode = EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_NO_PER_PROCESSOR_BUFFERING;
        p.BufferSize = 32;
        p.MinimumBuffers = 4;
        p.MaximumBuffers = 32;
        p.FlushTimer = 1;
        TRACEHANDLE trace = 0;
        ULONG rc = StartTraceW(&trace, logger, &p);
        if (rc != ERROR_SUCCESS)
            return rc;
        control = trace;
        rc = EnableTraceEx2(control, &dxgi, EVENT_CONTROL_CODE_ENABLE_PROVIDER, TRACE_LEVEL_VERBOSE, 2, 0, 0,
                            nullptr);
        if (rc != ERROR_SUCCESS)
            return rc;
        // Older D3D9 is optional. Never change any other ETW session.
        EnableTraceEx2(control, &d3d9, EVENT_CONTROL_CODE_ENABLE_PROVIDER, TRACE_LEVEL_VERBOSE, 2, 0, 0, nullptr);
        EVENT_TRACE_LOGFILEW log{};
        log.LoggerName = const_cast<LPWSTR>(logger);
        log.ProcessTraceMode =
            PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD | PROCESS_TRACE_MODE_RAW_TIMESTAMP;
        log.Context = this;
        log.EventRecordCallback = onRecord;
        consumer = OpenTraceW(&log);
        if (consumer == INVALID_PROCESSTRACE_HANDLE)
            return GetLastError();
        try {
            worker = std::thread([this] {
                TRACEHANDLE handle = consumer;
                ProcessTrace(&handle, 1, nullptr, nullptr);
                ended = true;
            });
        } catch (const std::system_error &) {
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        return ERROR_SUCCESS;
    }
    ~Session() {
        if (control)
            ControlTraceW(control, nullptr, &properties.props, EVENT_TRACE_CONTROL_STOP);
        if (consumer != INVALID_PROCESSTRACE_HANDLE)
            CloseTrace(consumer);
        if (worker.joinable())
            worker.join();
    }
    static void WINAPI onRecord(PEVENT_RECORD event) {
        auto *self = static_cast<Session *>(event->UserContext);
        const auto &h = event->EventHeader;
        const bool modern = h.ProviderId == dxgi;
        if ((!modern && h.ProviderId != d3d9) || !event->UserData || !h.ProcessId)
            return;
        const USHORT id = h.EventDescriptor.Id;
        const bool start = modern ? (id == 42 || id == 55) : id == 1;
        if (!start && !(modern ? (id == 43 || id == 56) : id == 2))
            return;
        const quint64 thread = (quint64(h.ProcessId) << 32) | h.ThreadId;
        const auto *bytes = static_cast<const unsigned char *>(event->UserData);
        if (start) {
            const int width = (h.Flags & EVENT_HEADER_FLAG_32_BIT_HEADER) ? 4 : 8;
            self->pending.remove(thread);
            if (event->UserDataLength < width + 4)
                return;
            quint64 chain = 0;
            uint32_t flags = 0;
            std::memcpy(&chain, bytes, width);
            std::memcpy(&flags, bytes + width, sizeof(flags));
            if (!chain || (modern && (flags & 1U)))
                return; // DXGI_PRESENT_TEST
            if (self->pending.size() >= 2048)
                self->pending.clear();
            self->pending.insert(thread, {chain, qpcUs(h.TimeStamp.QuadPart), USHORT(id + 1), modern});
            return;
        }
        if (event->UserDataLength < 4 || !self->pending.contains(thread))
            return;
        const auto item = self->pending.take(thread);
        uint32_t hr;
        std::memcpy(&hr, bytes, sizeof(hr));
        if (hr != 0 || item.stop != id || item.modern != modern)
            return;
        const auto key = std::make_pair(h.ProcessId, item.chain);
        std::lock_guard guard(self->lock);
        auto it = self->streams.find(key);
        if (it == self->streams.end()) {
            if (self->streams.size() >= 256)
                return;
            it = self->streams.insert(key, Stream{processName(h.ProcessId)});
        }
        it->lastSeen = item.us;
        if (!it->name.isEmpty())
            it->window.record(item.us);
    }
    Values collect(quint32 foreground, QString &status) {
        const auto now = nowUs();
        FrameWindow selected;
        QString name;
        int best = 0;
        {
            std::lock_guard guard(lock);
            for (auto it = streams.begin(); it != streams.end();) {
                if (now - it->lastSeen > 2200000) {
                    it = streams.erase(it);
                    continue;
                }
                const int recent = it->window.recentCount();
                const int score = recent + (foreground && it.key().first == foreground ? 20000 : 0);
                if (recent >= 4 && score > best && !it->window.stale(now)) {
                    best = score;
                    selected = it->window;
                    name = it->name;
                }
                ++it;
            }
        }
        auto values = selected.readings(now);
        status = values.isEmpty() ? QString("等待 DirectX 画面") : QString("DirectX · ") + name;
        return values;
    }
};
FrameSampler::FrameSampler() = default;
FrameSampler::~FrameSampler() = default;
Values FrameSampler::sample(bool requested, quint32 foreground, QString &status) {
    if (!requested) {
        session.reset();
        status.clear();
        retryAt = 0;
        return {};
    }
    const auto now = nowUs();
    if (session && session->ended)
        session.reset();
    if (!session && now >= retryAt) {
        auto next = std::make_unique<Session>();
        const auto err = next->start();
        if (!err)
            session = std::move(next);
        else {
            issue = err == ERROR_ACCESS_DENIED ? "帧率采集权限不足，请启用后台服务"
                                               : QString("帧率采集暂不可用（ETW %1）").arg(err);
            retryAt = now + 15000000;
        }
    }
    if (session)
        return session->collect(foreground, status);
    status = issue;
    return {};
}
} // namespace dp
