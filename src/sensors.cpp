#include "sensors.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QSettings>
#include <QFileInfo>
#include <QDir>
#include <QTime>
#include <QTimer>
#include <QElapsedTimer>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <tlhelp32.h>

namespace dp {
namespace {
class Module {
  public:
    HMODULE handle = nullptr;
    ~Module() {
        if (handle)
            FreeLibrary(handle);
    }
    template <class T> T get(const char *name) const {
        if (!handle)
            return nullptr;
        auto proc = GetProcAddress(handle, name);
        T typed = nullptr;
        static_assert(sizeof(typed) == sizeof(proc));
        memcpy(&typed, &proc, sizeof(proc));
        return typed;
    }
};
// Only consider loopback listeners owned by the local DeepCool sensor process.
QList<int> publishers() {
    QList<int> ports;
    QSet<DWORD> owners;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return {};
    PROCESSENTRY32W e{};
    e.dwSize = sizeof(e);
    if (Process32FirstW(snap, &e))
        do {
            if (_wcsicmp(e.szExeFile, L"deep_service.exe") == 0)
                owners.insert(e.th32ProcessID);
        } while (Process32NextW(snap, &e));
    CloseHandle(snap);
    if (owners.isEmpty())
        return {};
    ULONG n = 0;
    GetExtendedTcpTable(nullptr, &n, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0);
    if (n == 0)
        return {};
    QByteArray b(n, Qt::Uninitialized);
    if (GetExtendedTcpTable(b.data(), &n, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0) != NO_ERROR)
        return {};
    auto *t = reinterpret_cast<MIB_TCPTABLE_OWNER_PID *>(b.data());
    for (DWORD i = 0; i < t->dwNumEntries; ++i) {
        const auto &r = t->table[i];
        if (owners.contains(r.dwOwningPid) && r.dwLocalAddr == htonl(INADDR_LOOPBACK))
            ports << ntohs(USHORT(r.dwLocalPort));
    }
    std::sort(ports.begin(), ports.end());
    return ports;
}
// Optional ZeroMQ SUB adapter. No vendor binaries are copied into DPcool.
struct Feed {
    Module zmq;
    void *context = nullptr;
    void *subscriber = nullptr;
    int (*term)(void *) = nullptr;
    int (*closeSub)(void *) = nullptr;
    int (*recv)(void *, void *, size_t, int) = nullptr;
    QElapsedTimer attempt, last;
    Values previous;
    int portIndex = 0;
    void stop() {
        if (subscriber)
            closeSub(subscriber);
        if (context)
            term(context);
        subscriber = nullptr;
        context = nullptr;
    }
    ~Feed() { stop(); }
    void open() {
        attempt.start();
        const auto ports = publishers();
        if (ports.isEmpty())
            return;
        if (!zmq.handle) {
            QSettings cfg(
                "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Deep Cool Helper Service\\Parameters",
                QSettings::NativeFormat);
            const QFileInfo exe(cfg.value("Application").toString());
            if (exe.fileName().compare("deep_service.exe", Qt::CaseInsensitive) || !exe.exists())
                return;
            const QString dll = QDir::toNativeSeparators(exe.dir().filePath("libzmq-v143-mt-4_3_5.dll"));
            zmq.handle = LoadLibraryExW(reinterpret_cast<LPCWSTR>(dll.utf16()), nullptr,
                                        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        }
        auto create = zmq.get<void *(*)()>("zmq_ctx_new");
        auto socket = zmq.get<void *(*)(void *, int)>("zmq_socket");
        auto subscribe = zmq.get<int (*)(void *, int, const void *, size_t)>("zmq_setsockopt");
        auto connect = zmq.get<int (*)(void *, const char *)>("zmq_connect");
        recv = zmq.get<decltype(recv)>("zmq_recv");
        term = zmq.get<decltype(term)>("zmq_ctx_term");
        closeSub = zmq.get<decltype(closeSub)>("zmq_close");
        if (!create || !socket || !subscribe || !connect || !recv || !term || !closeSub)
            return;
        context = create();
        if (!context)
            return;
        subscriber = socket(context, 2); // ZMQ_SUB
        if (!subscriber) {
            stop();
            return;
        }
        const int linger = 0, queue = 4;
        subscribe(subscriber, 17, &linger, sizeof(linger));
        subscribe(subscriber, 24, &queue, sizeof(queue));
        const QByteArray endpoint = "tcp://127.0.0.1:" + QByteArray::number(ports.at(portIndex % ports.size()));
        if (subscribe(subscriber, 6, "sdkData#", 8) != 0 || connect(subscriber, endpoint.constData()) != 0)
            stop();
    }
    Values read() {
        if (!subscriber && (!attempt.isValid() || attempt.elapsed() > 5000))
            open();
        if (subscriber) {
            char buf[32768];
            for (int i = 0; i < 8; ++i) {
                int n = recv(subscriber, buf, sizeof(buf), 1); // ZMQ_DONTWAIT
                if (n <= 0 || n > int(sizeof(buf)))
                    break;
                Values v = Sensors::decode(QByteArray(buf, n));
                if (!v.isEmpty()) {
                    previous = v;
                    last.start();
                    attempt.restart();
                }
            }
            if (attempt.elapsed() > 5500) {
                stop();
                portIndex++;
                attempt.invalidate();
            }
        }
        if (last.isValid() && last.elapsed() < 3500)
            return previous;
        return {};
    }
};
struct Nvidia {
    Module nv;
    void *gpu = nullptr;
    bool active = false;
    struct Rates {
        unsigned gpu, memory;
    };
    struct Memory {
        unsigned long long total, free, used;
    };
    QElapsedTimer lastAttempt;
    void open() {
        lastAttempt.start();
        if (!nv.handle)
            nv.handle = LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto init = nv.get<int (*)()>("nvmlInit_v2");
        auto device = nv.get<int (*)(unsigned, void **)>("nvmlDeviceGetHandleByIndex_v2");
        if (init && device && (active || init() == 0)) {
            active = true;
            if (device(0, &gpu))
                gpu = nullptr;
        }
    }
    ~Nvidia() {
        auto end = nv.get<int (*)()>("nvmlShutdown");
        if (active && end)
            end();
    }
    void collect(Values &v) {
        // At boot the display driver can become ready after the service.
        if (!gpu && (!lastAttempt.isValid() || lastAttempt.elapsed() > 15000))
            open();
        if (!gpu)
            return;
        unsigned x = 0;
        Rates rates{};
        Memory mem{};
        auto temp = nv.get<int (*)(void *, unsigned, unsigned *)>("nvmlDeviceGetTemperature");
        auto clock = nv.get<int (*)(void *, unsigned, unsigned *)>("nvmlDeviceGetClockInfo");
        auto load = nv.get<int (*)(void *, Rates *)>("nvmlDeviceGetUtilizationRates");
        auto memory = nv.get<int (*)(void *, Memory *)>("nvmlDeviceGetMemoryInfo");
        auto power = nv.get<int (*)(void *, unsigned *)>("nvmlDeviceGetPowerUsage");
        auto fan = nv.get<int (*)(void *, unsigned *)>("nvmlDeviceGetFanSpeed");
        if (temp && !temp(gpu, 0, &x))
            v["gpu.temp"] = x;
        if (clock && !clock(gpu, 0, &x))
            v["gpu.clock"] = x;
        if (load && !load(gpu, &rates))
            v["gpu.load"] = rates.gpu;
        if (power && !power(gpu, &x))
            v["gpu.power"] = x / 1000.;
        if (fan && !fan(gpu, &x))
            v["gpu.fan"] = x;
        if (!v.contains("gpu.temp") && !v.contains("gpu.load") && !v.contains("gpu.power"))
            gpu = nullptr;
        if (gpu && memory && !memory(gpu, &mem) && mem.total && mem.used <= mem.total && mem.free <= mem.total) {
            v["gpu.total"] = mem.total / 1073741824.;
            v["gpu.free"] = mem.free / 1073741824.;
            v["gpu.mem"] = mem.used * 100. / mem.total;
            v["gpu.used"] = mem.used / 1073741824.;
        }
    }
};
quint64 as64(FILETIME f) {
    return (quint64(f.dwHighDateTime) << 32) | f.dwLowDateTime;
}
} // namespace
Values Sensors::decode(const QByteArray &frame) {
    Values v;
    if (!frame.startsWith("sdkData#") || frame.size() > 32768)
        return v;
    const auto doc = QJsonDocument::fromJson(frame.mid(8)).object();
    auto read = [&](QString key, QString section, QString field) {
        auto entry = doc.value(section).toObject().value(field);
        if (entry.isDouble() && entry.toDouble() >= 0 && entry.toDouble() < 1000000)
            v[key] = entry.toDouble();
    };
    for (const QString &dev : QStringList{"cpu", "gpu"}) {
        read(dev + ".temp", dev, "temperature");
        read(dev + ".load", dev, "usage");
        read(dev + ".clock", dev, "clock");
        read(dev + ".power", dev, "power");
    }
    read("ram.used", "memory", "used");
    read("ram.load", "memory", "usedRate");
    read("ram.clock", "memory", "clock");
    read("gpu.used", "gpu", "memUsage");
    read("disk.temp", "disk", "temperature");
    const double size = doc.value("gpu").toObject().value("memSize").toDouble();
    if (size > 0 && size < 1000000 && v.contains("gpu.used") && v["gpu.used"] <= size) {
        v["gpu.mem"] = v["gpu.used"] * 100. / size;
        v["gpu.total"] = size;
        v["gpu.free"] = size - v["gpu.used"];
    }
    read("board.v12", "mainboard", "v12");
    read("board.v5", "mainboard", "v5");
    const auto fans = doc.value("mainboard").toObject().value("fan").toObject();
    for (auto i = fans.begin(); i != fans.end(); ++i) {
        if (!i.value().isDouble() || i.value().toDouble() < 0 || i.value().toDouble() > 50000)
            continue;
        const auto key = i.key().toUpper();
        if (key == "CPU" || key == "CPU FAN")
            v["fan.cpu"] = i.value().toDouble();
        if (key.contains("PUMP") && (!v.contains("fan.pump") || key == "PUMP1"))
            v["fan.pump"] = i.value().toDouble();
    }
    return v;
}
struct Sensors::Private {
    Feed feed;
    Nvidia nvidia;
    quint64 total = 0, idle = 0;
    QElapsedTimer timer;
    QHash<ULONG64, QPair<ULONG64, ULONG64>> counts;
    void network(Values &v) {
        MIB_IF_TABLE2 *table = nullptr;
        if (GetIfTable2(&table) != NO_ERROR)
            return;
        const qint64 ms = timer.isValid() ? timer.restart() : 0;
        if (!timer.isValid())
            timer.start();
        double rx = 0, tx = 0;
        bool valid = false;
        QHash<ULONG64, QPair<ULONG64, ULONG64>> latest;
        for (ULONG i = 0; i < table->NumEntries; ++i) {
            auto &r = table->Table[i];
            if (r.OperStatus != IfOperStatusUp || !r.InterfaceAndOperStatusFlags.HardwareInterface)
                continue;
            auto id = r.InterfaceLuid.Value;
            latest[id] = {r.InOctets, r.OutOctets};
            if (!counts.contains(id) || ms <= 0)
                continue;
            auto old = counts.value(id);
            if (old.first > r.InOctets || old.second > r.OutOctets)
                continue;
            rx += double(r.InOctets - old.first);
            tx += double(r.OutOctets - old.second);
            valid = true;
        }
        FreeMibTable(table);
        counts = latest;
        if (valid) {
            v["net.rx"] = rx / 1000 / ms;
            v["net.tx"] = tx / 1000 / ms;
        }
    }
};
Sensors::Sensors(QObject *parent) : QObject(parent) {}
Sensors::~Sensors() = default;
void Sensors::start() {
    d = std::make_unique<Private>();
    auto *t = new QTimer(this);
    connect(t, &QTimer::timeout, this, &Sensors::sample);
    t->start(1000);
    sample();
}
void Sensors::sample() {
    emit ready(collect({}, false));
}
Snapshot Sensors::collect(const QJsonObject &hardware, bool fallback, const QString &pumpId) {
    if (!d)
        d = std::make_unique<Private>();
    Values v;
    FILETIME idle, kernel, user;
    if (GetSystemTimes(&idle, &kernel, &user)) {
        const auto t = as64(kernel) + as64(user), i = as64(idle);
        if (d->total && t > d->total)
            v["cpu.load"] = qBound(0., 100. - 100. * (i - d->idle) / (t - d->total), 100.);
        d->total = t;
        d->idle = i;
    }
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        v["ram.total"] = mem.ullTotalPhys / 1073741824.;
        v["ram.load"] = mem.dwMemoryLoad;
        v["ram.used"] = (mem.ullTotalPhys - mem.ullAvailPhys) / 1073741824.;
        v["ram.free"] = mem.ullAvailPhys / 1073741824.;
    }
    d->network(v);
    const auto time = QTime::currentTime();
    v["clock"] = time.hour() + time.minute() / 60.;
    v["uptime"] = GetTickCount64() / 3600000.;
    QJsonObject origins;
    for (auto i = v.cbegin(); i != v.cend(); ++i)
        origins[i.key()] = "Windows";
    d->nvidia.collect(v);
    for (auto i = v.cbegin(); i != v.cend(); ++i)
        if (!origins.contains(i.key()))
            origins[i.key()] = "NVIDIA NVML";
    const auto input = hardware["values"].toObject();
    for (auto it = input.begin(); it != input.end(); ++it) {
        if (findMetric(it.key()) && it.value().isDouble() && it.value().toDouble() >= 0 && !v.contains(it.key())) {
            v[it.key()] = it.value().toDouble();
            origins[it.key()] = it.key() == "ram.clock" ? "Windows SMBIOS" : "LibreHardwareMonitor";
        }
    }
    if (!pumpId.isEmpty()) {
        v.remove("fan.pump");
        origins.remove("fan.pump");
        for (const auto &entry : hardware["fans"].toArray()) {
            auto fan = entry.toObject();
            if (fan["id"].toString() == pumpId && fan["rpm"].isDouble()) {
                v["fan.pump"] = fan["rpm"].toDouble();
                origins["fan.pump"] = "主板 · " + fan["name"].toString();
            }
        }
    }
    bool usedFeed = false;
    if (fallback) {
        auto feed = d->feed.read();
        for (auto it = feed.cbegin(); it != feed.cend(); ++it) {
            if (v.contains(it.key()) || (it.key() == "fan.pump" && !pumpId.isEmpty()))
                continue;
            v[it.key()] = it.value();
            origins[it.key()] = "DeepCool 备用";
            usedFeed = true;
        }
    } else if (d->feed.subscriber) {
        d->feed.stop();
        d->feed.previous.clear();
        d->feed.last.invalidate();
        d->feed.attempt.invalidate();
    }
    derivePower(v);
    if (v.contains("pair.power"))
        origins["pair.power"] = "CPU + GPU";
    return {v,
            usedFeed                     ? "独立采集 + 备用"
            : input.contains("cpu.temp") ? "DPcool 独立采集"
            : v.contains("gpu.temp")     ? "Windows + NVIDIA"
                                         : "Windows",
            origins};
}
} // namespace dp
