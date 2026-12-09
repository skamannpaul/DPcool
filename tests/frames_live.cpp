// Opt-in integration test. A hidden Direct3D swap chain drives the service's ETW reader.
#include "frames.h"
#include "monitor.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <QTextStream>
#include <cmath>
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev,
                                   nullptr, &ctx);
    if (FAILED(hr)) {
        out << "D3D11 device " << Qt::hex << uint(hr) << Qt::endl;
        return 2;
    }
    ComPtr<IDXGIFactory2> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
        return 3;
    DXGI_SWAP_CHAIN_DESC1 config{};
    config.Width = config.Height = 64;
    config.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    config.SampleDesc.Count = 1;
    config.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    config.BufferCount = 2;
    config.Scaling = DXGI_SCALING_STRETCH;
    config.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    config.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    const auto hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"DPcool test", WS_POPUP, 0,
                                      0, 64, 64, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hwnd)
        return 3;
    ComPtr<IDXGISwapChain1> chain;
    hr = factory->CreateSwapChainForHwnd(dev.Get(), hwnd, &config, nullptr, nullptr, &chain);
    if (FAILED(hr)) {
        out << "Swap chain " << Qt::hex << uint(hr) << Qt::endl;
        return 4;
    }
    ComPtr<ID3D11Texture2D> back;
    ComPtr<ID3D11RenderTargetView> target;
    if (FAILED(chain->GetBuffer(0, IID_PPV_ARGS(&back))) ||
        FAILED(dev->CreateRenderTargetView(back.Get(), nullptr, &target)))
        return 5;
    dp::FrameSampler reader;
    QString status;
    const auto pid = GetCurrentProcessId();
    const bool service = app.arguments().contains("--service-status");
    dp::Monitor client(true);
    QJsonObject reply;
    QObject::connect(&client, &dp::Monitor::response, &app, [&](QJsonObject obj) { reply = obj; });
    auto poll = [&]() -> dp::Values {
        if (!service)
            return reader.sample(true, pid, status);
        client.request({{"op", "status"}, {"previewFrames", true}, {"foreground", qint64(pid)}});
        status = reply["frameStatus"].toString();
        const auto values = reply["values"].toObject();
        dp::Values result;
        for (auto k : {"game.fps", "game.low", "game.ms"})
            if (values.contains(k))
                result.insert(k, values[k].toDouble());
        return result;
    };
    poll();
    if (service && !reply["gameLayouts"].toBool())
        return 7;
    out << status << Qt::endl;
    QElapsedTimer time;
    time.start();
    int sent = 0;
    bool pass = false;
    for (int i = 0; i < (service ? 600 : 370) && time.elapsed() < 11000; ++i) {
        QCoreApplication::processEvents();
        const float color[] = {float(i % 8) * .11f, 0, 0, 1};
        ctx->ClearRenderTargetView(target.Get(), color);
        hr = chain->Present(0, DXGI_PRESENT_DO_NOT_WAIT);
        if (hr == S_OK)
            ++sent;
        if (i % 55 == 54) {
            auto data = poll();
            const auto fps = data.value("game.fps"), low = data.value("game.low"), ms = data.value("game.ms");
            const auto rate = sent * 1000. / qMax<qint64>(time.elapsed(), 1);
            out << status << " sent=" << sent << " elapsedRate=" << rate << " fps=" << fps << " low=" << low
                << " ms=" << ms << " hr=" << Qt::hex << uint(hr) << Qt::dec << Qt::endl;
            if (status.contains("dp_frame_probe", Qt::CaseInsensitive) && fps > 0 && low > 0 && ms > 0 &&
                std::abs(fps * ms - 1000) < .01 && std::abs(fps - rate) < rate * .27)
                pass = true;
        }
        QThread::msleep(13);
    }
    reader.sample(false, 0, status);
    chain.Reset();
    DestroyWindow(hwnd);
    return pass ? 0 : 6;
}
