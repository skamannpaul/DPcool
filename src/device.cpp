#include "device.h"
#include <windows.h>
#include <setupapi.h>
#include <winusb.h>
#include <tlhelp32.h>
#include <QSet>
#include <QTimer>
#include <QUuid>

namespace dp {
namespace {
const GUID lmClass = {0x13eb360b, 0xbc1e, 0x46cb, {0xac, 0x8b, 0xef, 0x3d, 0xa4, 0x7b, 0x40, 0x62}};
const GUID allUsb = {0xa5dcbf10, 0x6530, 0x11d2, {0x90, 0x1f, 0x00, 0xc0, 0x4f, 0xb9, 0x51, 0xed}};
QStringList enumerate(const GUID &guid) {
    HDEVINFO set = SetupDiGetClassDevsW(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE)
        return {};
    QStringList matches;
    SP_DEVICE_INTERFACE_DATA iface{};
    iface.cbSize = sizeof(iface);
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(set, nullptr, &guid, i, &iface); ++i) {
        DWORD need = 0;
        SetupDiGetDeviceInterfaceDetailW(set, &iface, nullptr, 0, &need, nullptr);
        if (need < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W) || need > 65536)
            continue;
        QByteArray bytes(need, Qt::Uninitialized);
        auto *info = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W *>(bytes.data());
        info->cbSize = sizeof(*info);
        if (!SetupDiGetDeviceInterfaceDetailW(set, &iface, info, need, nullptr, nullptr))
            continue;
        const QString name = QString::fromWCharArray(info->DevicePath);
        if (name.contains("usb#vid_3633&pid_0026#", Qt::CaseInsensitive))
            matches << name;
    }
    SetupDiDestroyDeviceInfoList(set);
    return matches;
}
bool official() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return true;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof(e);
    bool found = false;
    if (Process32FirstW(snap, &e))
        do {
            if (!_wcsicmp(e.szExeFile, L"DeepCool.exe")) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &e));
    CloseHandle(snap);
    return found;
}
} // namespace
Detection Device::discover() {
    auto matches = enumerate(lmClass);
    if (matches.isEmpty())
        matches = enumerate(allUsb);
    return {matches.value(0), official(), int(matches.size())};
}
QByteArray Device::packet(const QByteArray &payload) {
    if (payload.size() > 65535)
        return {};
    QByteArray r;
    r.append('\xAA');
    r.append(char(payload.size() & 255));
    r.append(char(payload.size() >> 8));
    quint16 crc = 0;
    for (char c : payload) {
        crc ^= quint16(quint8(c)) << 8;
        for (int i = 0; i < 8; i++)
            crc = quint16((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
    }
    r += payload;
    r.append(char(crc & 255));
    r.append(char(crc >> 8));
    return r;
}
QByteArray Device::pixels(const QImage &frame) {
    if (frame.size() != QSize(320, 240))
        return {};
    const QImage img = frame.convertToFormat(QImage::Format_RGB16, Qt::AvoidDither);
    QByteArray data(320 * 240 * 2, Qt::Uninitialized);
    for (int y = 0; y < 240; ++y)
        memcpy(data.data() + y * 640, img.constScanLine(y), 640);
    return data;
}
struct Device::Port {
    QString name;
    HANDLE file = INVALID_HANDLE_VALUE;
    WINUSB_INTERFACE_HANDLE usb = nullptr;
    bool initialized = false;
    int level = -1;
    ~Port() {
        if (usb)
            WinUsb_Free(usb);
        if (file != INVALID_HANDLE_VALUE)
            CloseHandle(file);
    }
    bool setup(const QString &path) {
        name = path;
        file = CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
        if (file == INVALID_HANDLE_VALUE || !WinUsb_Initialize(file, &usb))
            return false;
        USB_DEVICE_DESCRIPTOR descriptor{};
        ULONG got = 0;
        if (!WinUsb_GetDescriptor(usb, USB_DEVICE_DESCRIPTOR_TYPE, 0, 0, reinterpret_cast<PUCHAR>(&descriptor),
                                  sizeof(descriptor), &got) ||
            got != sizeof(descriptor) || descriptor.idVendor != 0x3633 || descriptor.idProduct != 0x0026)
            return false;
        USB_INTERFACE_DESCRIPTOR iface{};
        if (!WinUsb_QueryInterfaceSettings(usb, 0, &iface) || iface.bInterfaceNumber != 0 ||
            iface.bInterfaceClass != 0xff)
            return false;
        for (UCHAR i = 0; i < iface.bNumEndpoints; i++) {
            WINUSB_PIPE_INFORMATION endpoint{};
            if (WinUsb_QueryPipe(usb, 0, i, &endpoint) && endpoint.PipeType == UsbdPipeTypeBulk &&
                endpoint.PipeId == 0x01) {
                ULONG timeout = 1000;
                return WinUsb_SetPipePolicy(usb, 0x01, PIPE_TRANSFER_TIMEOUT, sizeof(timeout), &timeout);
            }
        }
        return false;
    }
    bool write(QByteArray data) {
        if (!usb || data.isEmpty())
            return false;
        ULONG n = 0;
        return WinUsb_WritePipe(usb, 1, reinterpret_cast<PUCHAR>(data.data()), ULONG(data.size()), &n, nullptr) &&
               n == ULONG(data.size());
    }
};
Device::Device(bool simulate) : mock(simulate) {}
Device::~Device() = default;
void Device::report(const Detection &d, const QString &note) {
    const bool busy = d.vendorRunning || d.devices > 1;
    QString desc = note;
    if (desc.isEmpty()) {
        if (mock)
            desc = port ? "模拟已连接" : "模拟设备";
        else if (d.devices > 1)
            desc = "检测到多个 LM 设备，请只连接一台";
        else if (!d.devices)
            desc = "未找到 LM-Series";
        else if (d.vendorRunning)
            desc = "官方程序正在运行";
        else
            desc = port ? "已连接" : "已识别";
    }
    emit status(d.devices > 0, busy, bool(port), desc);
}
void Device::scan() {
    const auto d = mock ? Detection{"demo", false, 1} : discover();
    if (port && (port->name != d.path || d.vendorRunning || d.devices != 1))
        port.reset();
    report(d);
}
void Device::open() {
    const auto d = mock ? Detection{"demo", false, 1} : discover();
    if (d.devices != 1 || d.vendorRunning) {
        port.reset();
        report(d);
        return;
    }
    if (port && port->name == d.path) {
        report(d);
        return;
    }
    port = std::make_unique<Port>();
    if (mock)
        port->name = d.path;
    else if (!port->setup(d.path)) {
        const auto code = GetLastError();
        port.reset();
        report(d, QString("WinUSB 连接失败 (%1)").arg(code));
        return;
    }
    report(d);
}
void Device::release() {
    port.reset();
    scan();
}
void Device::send(const QImage &frame, int brightness, quint64 id) {
    if (!port)
        open();
    if (!port) {
        emit written(id, false, "无法连接设备，请检查 USB 和官方程序");
        return;
    }
    const auto data = pixels(frame);
    if (data.size() != 153600) {
        emit written(id, false, "画面尺寸错误");
        return;
    }
    if (mock) {
        emit written(id, true, {});
        return;
    }
    if (official()) {
        release();
        emit written(id, false, "官方程序正在运行，已停止发送");
        return;
    }
    bool ok = true;
    if (!port->initialized) {
        ok = port->write(packet(QByteArray::fromHex("09")));
        port->initialized = ok;
    }
    int target = qBound(10, brightness, 100);
    if (ok && target != port->level) {
        QByteArray body = QByteArray::fromHex("06030000");
        body[2] = char(target);
        ok = port->write(packet(body));
        if (ok)
            port->level = target;
    }
    if (ok)
        ok = port->write(packet(QByteArray::fromHex("0001005802002c01"))) && port->write(data);
    if (!ok) {
        const auto code = GetLastError();
        port.reset();
        report(discover(), "传输中断");
        emit written(id, false, QString("USB 写入失败 (%1)").arg(code));
        return;
    }
    emit written(id, true, {});
}
} // namespace dp
