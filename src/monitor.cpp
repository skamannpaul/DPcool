#include "monitor.h"
#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QUuid>
#include <QtEndian>
#include <windows.h>
#include <winsvc.h>

namespace dp {
namespace {
struct ServiceHandle {
    SC_HANDLE value;
    ~ServiceHandle() {
        if (value)
            CloseServiceHandle(value);
    }
};
void hidden(QProcess &p) {
    p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) { a->flags |= CREATE_NO_WINDOW; });
}
} // namespace
Monitor::Monitor(bool probe, QString testPipe, quint32 testPid)
    : readonly(probe), test(!testPipe.isEmpty()), name(testPipe), serverPid(testPid) {
    executable = QCoreApplication::applicationDirPath() + "/DPcoolService.exe";
}
Monitor::~Monitor() {
    releasePortable();
}
void Monitor::start() {
    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] { request({{"op", "status"}}); });
    timer->start(500);
    request({{"op", "status"}});
}
void Monitor::releasePortable() {
    if (!portable)
        return;
    if (portable->state() == QProcess::Running) {
        exchange({{"op", "finishLocal"}});
    }
    portable->closeWriteChannel();
    if (portable->state() != QProcess::NotRunning && !portable->waitForFinished(5200)) {
        portable->kill();
        portable->waitForFinished(1500);
    }
    delete portable;
    portable = nullptr;
    revision.clear();
}
void Monitor::stop() {
    if (timer)
        timer->stop();
    releasePortable();
}
QString Monitor::detect() {
    if (test) {
        running = true;
        return {};
    }
    installed = running = automatic = false;
    const bool onlyService = readonly && QCoreApplication::arguments().contains("--service-status");
    if (!readonly || onlyService) {
        ServiceHandle scm{OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT)};
        if (!scm.value)
            return "无法查询 Windows 服务";
        ServiceHandle service{
            OpenServiceW(scm.value, L"DPcoolMonitor", SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG)};
        if (!service.value && GetLastError() != ERROR_SERVICE_DOES_NOT_EXIST)
            return "无法读取后台服务状态";
        if (service.value) {
            installed = true;
            releasePortable();
            SERVICE_STATUS_PROCESS status{};
            DWORD n = 0;
            QByteArray config(8192, Qt::Uninitialized);
            auto *c = reinterpret_cast<QUERY_SERVICE_CONFIGW *>(config.data());
            if (QueryServiceConfigW(service.value, c, DWORD(config.size()), &n))
                automatic = c->dwStartType == SERVICE_AUTO_START;
            if (QueryServiceStatusEx(service.value, SC_STATUS_PROCESS_INFO, reinterpret_cast<BYTE *>(&status),
                                     sizeof(status), &n)) {
                running = status.dwCurrentState == SERVICE_RUNNING;
                serverPid = status.dwProcessId;
            }
            name = "DPcool.Monitor.1";
            return running ? QString() : QString("后台服务已停止");
        }
    }
    if (onlyService)
        return "后台服务未安装";
    if (!portable || portable->state() == QProcess::NotRunning) {
        if (retry.isValid() && retry.elapsed() < 5500)
            return "独立采集进程未就绪";
        retry.start();
        releasePortable();
        name = "DPcool.User." + QUuid::createUuid().toString(QUuid::WithoutBraces);
        portable = new QProcess(this);
        hidden(*portable);
        portable->setWorkingDirectory(QCoreApplication::applicationDirPath());
        portable->setStandardOutputFile(QProcess::nullDevice());
        portable->setStandardErrorFile(QProcess::nullDevice());
        portable->start(executable, {readonly ? "--readonly" : "--portable", name,
                                     QString::number(QCoreApplication::applicationPid())});
        if (!portable->waitForStarted(3000))
            return "找不到 DPcoolService.exe";
        serverPid = quint32(portable->processId());
    }
    running = true;
    return {};
}
QJsonObject Monitor::exchange(const QJsonObject &command) {
    auto data = QJsonDocument(command).toJson(QJsonDocument::Compact);
    if (data.size() > 2 * 1024 * 1024)
        return {{"error", "提交的布局过大"}};
    QLocalSocket socket;
    socket.connectToServer(name);
    if (!socket.waitForConnected(650))
        return {};
    ULONG pid = 0;
    if (!serverPid || !GetNamedPipeServerProcessId(reinterpret_cast<HANDLE>(socket.socketDescriptor()), &pid) ||
        pid != serverPid)
        return {};
    QByteArray frame(4, Qt::Uninitialized);
    qToLittleEndian<quint32>(quint32(data.size()), frame.data());
    frame.append(data);
    if (socket.write(frame) != frame.size())
        return {};
    QElapsedTimer deadline;
    deadline.start();
    auto fill = [&](qint64 size) {
        while (socket.bytesAvailable() < size) {
            const int remaining = 7500 - int(deadline.elapsed());
            if (remaining <= 0 || !socket.waitForReadyRead(remaining))
                return false;
        }
        return true;
    };
    socket.flush();
    if (!fill(4))
        return {};
    quint32 n = qFromLittleEndian<quint32>(socket.read(4).constData());
    if (n < 2 || n > 4194304 || !fill(n))
        return {};
    auto result = QJsonDocument::fromJson(socket.read(n)).object();
    socket.write("\1", 1);
    socket.flush();
    if (socket.bytesToWrite())
        socket.waitForBytesWritten(500);
    socket.disconnectFromServer();
    return result;
}
QString Monitor::manage(const QString &action) {
    static const QStringList allowed{"install", "remove", "start", "stop", "auto", "manual"};
    if (readonly || test || !allowed.contains(action))
        return "不允许的服务操作";
    QProcess control;
    hidden(control);
    control.setWorkingDirectory(QCoreApplication::applicationDirPath());
    control.start(executable, {"--manage", action});
    if (!control.waitForStarted(3000) || !control.waitForFinished(60000))
        return "后台服务操作超时";
    retry.invalidate();
    revision.clear();
    if (control.exitStatus() != QProcess::NormalExit || control.exitCode() != 0)
        return "操作未完成，请检查管理员授权和安装文件";
    return {};
}
void Monitor::request(QJsonObject command) {
    QString op = command["op"].toString();
    QString error;
    if (op == "manage") {
        error = manage(command["action"].toString());
        command = {{"op", "status"}};
    }
    const auto unavailable = detect();
    QJsonObject reply;
    if (unavailable.isEmpty()) {
        if (op == "status" && !readonly && !test && (previewFrames || tracking)) {
            DWORD pid = 0;
            GetWindowThreadProcessId(GetForegroundWindow(), &pid);
            command["foreground"] = qint64(pid == GetCurrentProcessId() ? 0 : pid);
            command["previewFrames"] = previewFrames;
        }
        command["revision"] = revision;
        reply = exchange(command);
    }
    const bool live = reply["version"].toInt() == 1;
    tracking = !reply["frameStatus"].toString().isEmpty();
    if (live)
        revision = reply["revision"].toString();
    else {
        revision.clear();
        reply["status"] = unavailable.isEmpty() ? "等待后台连接" : unavailable;
        if (op != "status" && op != "manage" && error.isEmpty())
            error = "后台未响应，请稍后重试";
    }
    if (!error.isEmpty())
        reply["error"] = error;
    reply["op"] = op;
    reply["online"] = live;
    reply["installed"] = installed;
    reply["running"] = running;
    reply["automatic"] = automatic;
    emit response(reply);
}
} // namespace dp
