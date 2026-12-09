# DPcool 项目结构与使用指南

**适用版本 0.5.1 · Windows x64 · DeepCool LM-Series · 320 × 240**

DPcool 把机箱里的水冷屏变成一块实时监控面板。你在电脑上选择布局、调整组件并推送，后台负责采集数据和刷新屏幕。水冷屏只负责展示，所有操作都在电脑端完成。

<a id="guide" name="guide"></a>

| 我想做什么 | 从这里开始 |
| --- | --- |
| 第一次使用，确认设备能不能用 | [01 适用范围](#scope) · [02 编辑和推送](#start) · [03 后台运行](#background) |
| 查某个数字的来源，解决没有读数的问题 | [04 数据来源](#readings) · [05 常见问题](#troubleshooting) |
| 接手代码，了解程序如何协作 | [06 整体架构](#architecture) · [07 目录结构](#tree) · [08 模块索引](#modules) |
| 研究显示与保存机制 | [09 布局和屏幕传输](#display) · [10 配置与迁移](#config) |
| 编译、修改和发布 | [11 构建与部署](#build) · [12 二次开发](#extend) · [13 测试与验证](#verify) · [14 第三方依赖](#licenses) |

## 使用篇

<a id="scope" name="scope"></a>

### 01 适用范围

| 项目 | 当前支持情况 |
| --- | --- |
| 设备 | 单台使用 WinUSB 的 DeepCool LM-Series，USB 硬件 ID 为 `VID_3633&PID_0026`。可在 Windows 设备管理器的“属性 → 详细信息 → 硬件 ID”中核对 |
| 屏幕 | 横向 320 × 240，支持 0°、90°、180°、270°。竖向编辑区为 240 × 320 |
| 数据 | 31 个可选指标，涵盖 CPU、GPU、显存、内存、风扇、水泵、存储、网络、时间和游戏帧率。可读数量取决于驱动、权限和当前负载 |
| 控制范围 | 编辑、推送、亮度与轮播。只读取转速，不调节风扇、水泵或散热策略，不刷固件 |
| 官方软件 | 独立采集默认开启，官方备用源默认关闭。使用 DPcool 不要求卸载官方软件。准备连接实屏时，请先退出官方界面和托盘程序 |

> **实屏兼容性仍需验证。** 0.5.0 已完成设备识别、模拟推送和本机传感器测试。USB 写入成功只表示数据已发出，首次使用仍需目视确认方向、颜色、亮度和持续刷新。其他型号即使外观相同，也不能据此推断兼容。

<a id="start" name="start"></a>

### 02 从预览到第一次推送

- **Windows 运行包**　完整解压后，双击包内的 `DPcool.exe`。请保留同目录的 DLL、后台程序和插件子目录。
- **源码包**　先按[构建步骤](#build)生成 `dist\DPcool\DPcool.exe`。`build\` 可能留有旧版本或测试文件，分发时以本次部署生成的完整目录为准。

想先熟悉界面，可在程序所在目录打开 PowerShell，运行 `.\DPcool.exe --demo`。演示模式使用模拟设备和示例读数，不写入 USB、正式配置或登录启动项。退出演示后，正常启动程序再进行实屏操作。

![DPcool 编辑器截图。左侧选择主题和组件，中间预览屏幕，右侧设置夜间模式、显存预警和组件属性。图中为模拟数据。](docs/images/0.5-editor.png)

下面以“突出游戏帧率，同时查看显存和水泵转速”为例。

1. 在 **设置 → 传感器诊断** 核对“已用显存”“显存总量”和“水泵转速”的当前读数与来源。主题缩略图使用示例数据，判断采集是否成功请看诊断页。
2. 打开 **主题库 → 游戏 → 帧率优先**。右侧“游戏布局”中选择“水泵转速”，调整夜间模式和显存预警。预警默认 90%，可设 50%～100%，达到阈值时用黄色提示。
3. 拖动组件移动，拖边缘或角点缩放。左下角的组件列表可以隐藏、锁定或调整层级。要删除组件，将鼠标移到该行，点击行尾的垃圾桶。按 `Ctrl+Z` 可撤销。想保留原布局，可先另存到“我的”。用 **1:1** 检查小字与单位。
4. 如果只显示一页，关闭“多页自动轮播”。退出官方程序后，点击 **推送到水冷屏** 或按 `Ctrl+Enter`。单独点“连接”只打开设备，不会提交草稿。
5. 切到 **上次推送** 可查看已发送布局。回到“编辑预览”再改动时，草稿会自动保存，实屏继续使用上次成功推送的布局。要让新布局生效，再推送一次。

**怎么调整顶栏时间**

三套游戏布局默认按 `12-09 周三 18:41:08` 显示电脑本地时间。在右侧“游戏布局”中可以单独开关日期、星期、秒数，也可把日期切换为“年-月-日”。全部关闭后只保留时分。开启秒数时，后台会在每个整秒使用最新读数刷新时钟，传感器仍按原设置采样。即使把采集周期设为 5 秒，时钟也能逐秒更新。

这些设置随主题和副本分别保存。竖屏会优先精简标题和装饰。顶栏被隐藏、删除，或改为其他参数、样式时，相关开关随之隐藏。编辑后需再次推送才能更新实屏。

**如何选主题**

| 关注点 | 推荐入口 | 屏幕重点 |
| --- | --- | --- |
| 游戏占用了多少显存 | 显存优先 | 分段圆环显示占比，同时保留已用量、总量、剩余量和帧率 |
| 游戏流畅度 | 帧率优先 | 放大 FPS，旁边显示 1% Low 和帧时间，默认夜间模式 |
| 不开游戏也要常看 | 硬件全览 | CPU 与 GPU 的温度、频率、负载和功耗，另有内存、显存与水泵。默认布局无需帧事件 |
| 想看功耗变化或精简画面 | 功耗曲线、夜光双环、黑白排版等 | 可用 17 套内置布局作为起点。查看[完整主题库界面](docs/images/0.5-library.png) |

![游戏布局对照。由左到右为显存优先、帧率优先、硬件全览。上排为日间示例，下排为夜间显存预警示例，均使用模拟数据。](docs/images/0.5-games.png)

在“设置 → 常规与显示”中开启 **多页轮播**，后台会按编号顺序播放。取消某页再选中，可把它移至末尾。首次开启时会自动选中两页，请核对勾选项。每页停留 5～300 秒。调整亮度、顺序或停留时间后，点击“推送轮播”。空白页和全部隐藏的页面可以保存，但不能用于推送。

<a id="background" name="background"></a>

### 03 关闭编辑器后怎样继续刷新

| 运行方式 | 如何使用 | 完全退出编辑器后 |
| --- | --- | --- |
| 随界面运行 | 未安装服务时，编辑器自动启动独立采集进程 | 采集和刷新停止。关闭窗口后仍驻留托盘时，程序还在运行 |
| Windows 后台服务 | 进入“设置 → 后台服务”，选择“安装并启动服务”，按系统提示授权。安装后重新推送一次布局 | `DPcoolMonitor` 可继续采集并刷新已推送的页面，也可在登录前启动 |
| 演示 | 带 `--demo` 启动编辑器 | 不使用真实设备，不保存演示改动 |

三个开关分别控制不同阶段。

- **登录 Windows 后自动启动编辑器** 位于“常规与显示”，默认关闭。可另选登录时是否显示主窗口。
- **开机启动后台服务** 位于“后台服务”。服务首次安装后默认自动启动，也可以改为手动。
- **启动时恢复上次推送** 决定后台重新启动后是否继续播放。手动点击“断开”会释放设备并保持停止，重新推送即可恢复。

已经安装服务但将其停止后，编辑器会等待服务启动，避免另开进程争用设备。从 0.5.0 或更早版本升级时，如果界面提示后台版本过旧，请在“后台服务”点击“更新服务”。只替换编辑器文件不会更新已安装的服务。

<a id="readings" name="readings"></a>

### 04 数据从哪里来

本表列出全部 31 个指标。可以用表内的键名直接搜索源文件。诊断页的“数据来源”显示本次实际使用的来源。

| 指标与单位 | 代码键名 | 默认来源及读法 |
| --- | --- | --- |
| CPU 占用（%） | `cpu.load` | Windows 处理器时间差，首次采样可能暂缺 |
| CPU 温度、频率、功耗（°C、MHz、W） | `cpu.temp`、`cpu.clock`、`cpu.power` | LibreHardwareMonitor 读取 CPU Package 温度和功耗，频率取符合条件的最高核心时钟 |
| GPU 温度、占用、频率、功耗 | `gpu.temp`、`gpu.load`、`gpu.clock`、`gpu.power` | NVIDIA NVML，当前选取设备索引 0。不同显卡或驱动可能只支持部分字段 |
| 显存占比、已用、总量、剩余 | `gpu.mem`、`gpu.used`、`gpu.total`、`gpu.free` | NVML 显存信息。占比单位为 %，容量按 1024³ 字节换算，界面标为 GB。驱动报告的显存总量可能略小于标称容量 |
| 内存占比、已用、总量、可用 | `ram.load`、`ram.used`、`ram.total`、`ram.free` | Windows 物理内存统计，容量换算与显存一致 |
| 内存速率（MT/s） | `ram.clock` | Windows WMI 的 `Win32_PhysicalMemory.ConfiguredClockSpeed`，表示配置速率 |
| 风扇与水泵 | `gpu.fan`、`fan.cpu`、`fan.pump` | NVML 返回显卡风扇百分比。主板 CPU 风扇和水泵使用 RPM，可在后台设置中手动绑定水泵通道 |
| 主板电压、硬盘温度 | `board.v12`、`board.v5`、`disk.temp` | 主板电压以 V 显示。硬盘温度取各盘有效综合温度中的最高值，磁盘更新频率较低 |
| 下载、上传（MB/s） | `net.rx`、`net.tx` | Windows 活动硬件网卡的字节计数差，反映整机流量 |
| 本地时间、运行时长（h） | `clock`、`uptime` | 系统本地时钟与 Windows 启动后的运行时间 |
| CPU 与 GPU 合计功耗（W） | `pair.power` | 两项都有读数时相加，不含其他部件。整瓦展示时先分别取整再相加 |
| 游戏帧率、低帧、帧时间 | `game.fps`、`game.low`、`game.ms` | Windows 事件跟踪（ETW）统计应用提交画面的时间间隔，单位依次为 FPS、FPS、ms |

**独立采集与备用源**

Windows 和 NVIDIA 读数可独立工作。“独立硬件采集”控制 CPU 封装、主板、存储等底层传感器读取。“DeepCool 备用数据源”只补缺项。若打算卸载官方程序，先关闭备用源，在诊断页核对所需指标，尤其是水泵通道。主板读数可能受权限、驱动和硬件支持限制。

**游戏帧率如何计算**

带有可见帧率组件的预览或播放列表会按需启用 DXGI、D3D9 事件采集。编辑器运行时优先匹配前台进程，否则在候选交换链中选取近期提交最活跃的一条。请核对右侧显示的进程名。程序不注入游戏，也不录制画面。

- FPS 和平均帧时间使用最近约 1 秒的有效提交间隔。屏幕显示的 FPS 可以是 144，水冷屏仍按设置的采集周期更新数字。
- 1% Low 使用最近最多 10 秒内最慢 1% 帧间隔的平均值换算，至少积累 100 个有效间隔才显示。它不等于最低单帧 FPS。
- 应用提交帧率与最终显示帧率可能不同，尤其涉及插帧或丢帧时。没有产生受支持事件的游戏可能没有读数，包括部分使用 Vulkan 或 OpenGL 的程序。

<a id="troubleshooting" name="troubleshooting"></a>

### 05 常见问题

| 现象 | 优先检查 |
| --- | --- |
| 缩略图有数字，主画布出现“—” | 缩略图使用示例值。“—”表示本次未取得读数，数值 0 则可能是有效结果。查看“设置 → 传感器诊断” |
| 能看到 CPU 占用，读不到温度或功耗 | 检查独立硬件采集、服务状态、权限和主板支持情况。诊断若提示 PawnIO，请核对驱动环境。DPcool 不自动安装内核驱动 |
| 水泵读数缺失或像风扇转速 | 在“后台服务 → 水泵转速通道”中核对主板实际接线与通道名称。更改绑定只改变读取来源 |
| FPS 暂缺或看起来像其他程序 | 选择带帧率组件的页面，切回游戏，等待采样并核对进程名。遇到权限提示先检查后台服务。1% Low 需要更长的采样时间 |
| 设备已识别但无法连接 | 核对 USB ID、WinUSB、设备数量和官方托盘程序。当前只支持一台匹配设备。先尝试“重新检测” |
| 重启后没有恢复，或者显示旧布局 | 检查当前运行方式、恢复开关和“上次推送”。安装服务、切换运行方式、手动断开或更改草稿后，均应核对是否需要重新推送 |

更多日常操作和快捷键见 [README](README.md)。下半篇面向需要查看源码、排查问题或增加功能的读者。

## 开发篇

<a id="architecture" name="architecture"></a>

### 06 一次推送如何完成

正式运行时，编辑器负责布局和预览，后台进程负责采样、渲染与 USB 写入。两者共享同一套 C++ 排版和绘制代码。编辑器把布局发给后台，后台取得最新读数后自行生成每一帧，因此安装服务后可以完全退出编辑器。

```text
DPcool.exe  桌面编辑器
  ├─ QML → Studio → Canvas  编辑布局并绘制本地预览
  └─ Studio → Monitor       提交当前页或轮播列表
       │
       │  本机命名管道传递 JSON
       │  ↓ 页面、设置和请求    ↑ 读数、状态和回复
       ↓
DPcoolService.exe  随界面运行的进程或 Windows 服务
  ├─ Host.cs → Hardware.cs  读取处理器、主板和存储传感器
  └─ Host.cs → DPcoolRuntime.dll
                 ├─ Sensors + FrameSampler  合并硬件和游戏读数
                 ├─ render → toPanel        绘制画面并应用方向
                 └─ Device → WinUSB         发送 RGB565 帧
                                ↓
                         LM-Series 水冷屏
```

| 步骤 | 关键入口 | 发生了什么 |
| --- | --- | --- |
| 1. 选择和编辑 | `Studio::choose`、`change`、`layerAction` | 修改所选主题的草稿，保留撤销历史。`Canvas` 在桌面上叠加选框和网格 |
| 2. 提交 | `Studio::push`、`playlist` | 收集当前页或轮播页，检查可见组件和设备状态，提交页面、亮度和停留时间 |
| 3. 通信 | `Monitor::request`、`exchange` → `Host.Listen` | 编辑器连接已安装服务或便携进程。后台将本机请求放入队列，由主循环串行调用原生接口 |
| 4. 校验并发送首帧 | `Runtime::exchange` → `Display::load` → `Runtime::send` | 检查页面、可见性和传感器状态。只有首帧发送成功，后台才替换活动播放列表并尝试保存快照 |
| 5. 持续刷新 | `Host.Run` → `Runtime::sample` | 后台合并最新读数、更新历史和轮播位置，再次渲染并发送。编辑器通过 `Studio::handleReply` 更新数据与状态 |

**为什么推送失败后上次的页面还在？** 后台先用候选布局尝试首帧写入。失败时保留原来的已提交布局，USB 连接若中断仍需恢复。若首帧成功后保存文件失败，当前播放和重启后的恢复状态也可能不同，界面会显示后台保存警告。

**进程间通信。** 已安装服务使用 `DPcool.Monitor.1`，便携进程使用带唯一后缀的 `DPcool.User.` 管道。消息由 4 字节小端长度和 UTF-8 JSON 组成，请求上限 2 MiB，响应上限 4 MiB。客户端读取响应后回写一个确认字节。管道限制本机访问，客户端核对服务端进程 ID。内部硬件采样由宿主提交，客户端不能借一条普通请求伪造采样。

- `status` 查询读数与状态，`scan` 请求重新检测，`connect` 和 `disconnect` 管理设备，`prefs` 更新后台偏好，`push` 提交播放列表。
- `tick` 表示采样批次，`frames` 表示成功写入的屏幕帧数，`shown` 表示当前页索引。`revision` 用于判断是否需要返回整份播放列表。`gameLayouts` 和 `gameClock` 分别标记后台对游戏布局和扩展时钟的支持。单独刷新时钟时只增加 `frames`，不追加传感器历史。
- 服务安装、更新和卸载由 `Monitor::manage` 启动 `DPcoolService.exe --manage` 处理。后台接收结构化数据，USB 指令由设备模块生成。

<a id="tree" name="tree"></a>

### 07 目录结构

下图按职责列出源码、说明和默认生成目录。同名的 C++ 头文件与实现合并列出。生成目录可以通过构建参数改到其他位置。

```text
DPcool/
├── README.md                 日常操作与使用说明
├── PROJECT_STRUCTURE.md      本文
├── CMakeLists.txt            C++ 目标、QML 资源和 CTest 测试注册
├── build.cmd                 Windows 构建、测试与部署入口
├── .clang-format             C++ 格式规则
├── .gitignore                构建目录、发布目录与本地设置的忽略规则
├── docs/images/              文档配图，含编辑器、主题库和游戏布局
├── src/                      C++20 桌面逻辑与原生运行库
│   ├── main.cpp              程序启动、托盘、命令行与离屏检查
│   ├── studio.h/.cpp         编辑状态、历史、配置和发送协调
│   ├── canvas.h/.cpp         画布、命中测试、拖动与缩放
│   ├── layout.h/.cpp         指标、布局、校验和序列化
│   ├── render.h/.cpp         公共绘制、RGB565 与旋转
│   ├── game.cpp              三种游戏布局与专用绘制
│   ├── monitor.h/.cpp        后台发现、管道客户端和服务管理入口
│   ├── runtime.cpp           后台原生接口、播放列表、定时刷新
│   ├── sensors.h/.cpp        数据采集、合并、来源记录
│   ├── frames.h/.cpp         帧事件采集与帧间隔统计
│   └── device.h/.cpp         USB 识别、连接、封包和写入
├── qml/                      Qt Quick 界面
│   ├── Main.qml              主窗口、工具栏、设备状态、推送与快捷键
│   ├── Library.qml           主题列表、主题库、收藏和自定义主题
│   ├── Layers.qml            图层列表、排序、锁定、隐藏和删除
│   ├── Workspace.qml         编辑预览、上次推送、缩放和辅助工具
│   ├── Inspector.qml         组件属性、阈值、夜间模式和右下角指标
│   ├── SettingsPanel.qml     登录、显示、轮播和设置页签
│   ├── MonitorPanel.qml      服务管理、采集设置和传感器诊断
│   └── Action.qml、Choice.qml、Toggle.qml、NumberBox.qml、Icon.qml
│                            通用按钮、选择框、开关、数字输入和图标
├── service/                  C# 后台宿主
│   ├── Program.cs            模式选择与程序入口
│   ├── Host.cs               服务生命周期、管道、队列与采样线程
│   ├── Hardware.cs           硬件传感器读取和通道筛选
│   ├── Setup.cs              服务安装、更新、启动、停止和卸载
│   ├── build.ps1             依赖恢复、哈希校验、编译和复制
│   ├── DPcoolService.exe.config  .NET 运行配置
│   ├── packages.lock.json    包名、版本、程序集路径和 SHA-256
│   └── NOTICES.txt、MPL-2.0.txt  依赖来源与许可文本
├── packaging/                app.rc 版本资源与 dpcool.ico 图标
├── tests/                    core.cpp、layers.cpp、service.ps1、frames_live.cpp
├── build/                    默认生成目录，包含测试程序和构建缓存
└── dist/DPcool/              默认发布目录，包含可运行程序及配套文件
```

源码包可以不含 `build/` 和 `dist/`。交付项目文档时保留 `docs/images/` 及原文件名，下面的代码链接也依赖这套相对目录结构。

<a id="modules" name="modules"></a>

### 08 通过模块定位代码

| 需要理解的行为 | 文件和入口 |
| --- | --- |
| 程序如何启动 | [main.cpp](src/main.cpp) 注册 `Lcd` 类型，把 `Studio` 暴露为 `backend`，加载 [Main.qml](qml/Main.qml)。[CMakeLists.txt](CMakeLists.txt) 将 QML 打包为应用资源 |
| 选择主题后如何刷新 | [studio.h](src/studio.h) 暴露 `ui`、`stats` 和 `notice`。[studio.cpp](src/studio.cpp) 的 `sync`、`receive`、`redraw` 分别处理编辑同步、读数更新和重绘 |
| 鼠标如何变成屏幕坐标 | [Workspace.qml](qml/Workspace.qml) 管理预览区域，[canvas.cpp](src/canvas.cpp) 的 `edgeAt`、`reshape` 和鼠标事件处理命中、缩放与边界 |
| 主题、图层和参数在哪里修改 | [Library.qml](qml/Library.qml)、[Layers.qml](qml/Layers.qml)、[Inspector.qml](qml/Inspector.qml) 调用 `Studio` 修改草稿。设置入口在 [SettingsPanel.qml](qml/SettingsPanel.qml) 与 [MonitorPanel.qml](qml/MonitorPanel.qml) |
| 指标与画面如何对应 | [layout.h](src/layout.h) 定义数据结构，[layout.cpp](src/layout.cpp) 提供 `catalog`、`preset`、`Page::load`。通用绘制在 [render.cpp](src/render.cpp)，专用布局在 [game.cpp](src/game.cpp) |
| 哪个进程持有设备 | [monitor.cpp](src/monitor.cpp) 的 `detect` 负责选择服务或便携进程。[Program.cs](service/Program.cs) 选择后台模式，[Setup.cs](service/Setup.cs) 管理服务安装及启动类型 |
| C# 如何调用 C++ | [Host.cs](service/Host.cs) 通过 P/Invoke 调用 [runtime.cpp](src/runtime.cpp) 导出的 `dpStart`、`dpExchange`、`dpClockDelay`、`dpStop`，分别完成初始化、请求或采样处理、时钟刷新与下次唤醒计算、资源释放 |
| 从哪里取得读数 | [Hardware.cs](service/Hardware.cs) 的 `Read` 和 `Visit` 读取底层硬件。[sensors.cpp](src/sensors.cpp) 的 `Sensors::collect` 合并 Windows、NVML、硬件读数和备用源。[frames.cpp](src/frames.cpp) 单独维护游戏帧时间窗 |
| USB 写入失败如何追踪 | [device.cpp](src/device.cpp) 中依次查看 `Device::discover`、`Port::setup`、`Device::send` 和 `Port::write`，再检查后台返回的 `status`、`error` 和 `warning` |

**构建产物之间的关系**

`dp_core` 是编辑器和 Qt 测试链接的静态库。`DPcoolRuntime.dll` 是后台加载的 C++ 动态库。`DPcoolService.exe` 是 [service/build.ps1](service/build.ps1) 单独编译的 C# 宿主。修改共享渲染或采集逻辑后，需要同时更新编辑器和后台运行库。已安装的服务在自己的安装目录中加载文件。

<a id="display" name="display"></a>

### 09 布局、渲染和屏幕传输

| 对象 | 作用 | 维护时要注意 |
| --- | --- | --- |
| `Metric` | 用 `key`、名称、单位、满量程和小数位描述一种数据 | 键名用于贯通采集、界面和配置。满量程只控制图形比例 |
| `Values`、`History` | 保存当前数值和每个指标最近最多 30 个采样点 | 指标缺失时清除对应历史，避免旧值停留。采样间隔变化时，30 个点所覆盖的时间也会改变 |
| `Piece` | 一个可编辑的组件，含数据键、样式、矩形、名称、颜色和锁定状态 | 最小尺寸 36 × 18，允许重叠。隐藏组件不输出，锁定组件仍可显示 |
| `Page` | 保存主题编号、方向、组件顺序、名称和游戏显示设置 | 每页最多 32 个组件。`Page::sameDisplay` 忽略锁定状态及隐藏项细节，`Page::arrange` 会避让锁定项 |
| `Display` | 后台保存的播放列表、亮度和每页停留时间 | 接受 1～256 页，每页至少有一个可见组件。亮度为 10～100，停留时间为 5～300 秒 |

**主题编号与界面顺序分开维护。** `Theme` 中编号 0～13 为原有主题，14、15、16 分别对应显存优先、帧率优先和硬件全览。`Studio::ui` 可以把游戏主题排在列表前面，保存文件仍使用原编号。

游戏布局在 `gamePreset` 中为组件分配 `slot`。拖动或重排列表时，槽位身份随组件保留。`paintGameCell` 按原槽位匹配专用画法，最后两个预设槽位用于底栏。更换不匹配的参数或样式时，`drawPage` 会回到通用绘制。新增游戏布局时要同时检查横屏和竖屏。

**画面怎样传到水冷屏**

1. `drawPage` 绘制可见组件。编辑器放大时可按比例重绘，1:1 预览使用原始帧。`Canvas::paint` 额外绘制的网格、选框和缩放手柄不会发往 USB。
2. `render` 将画面转换为 `QImage::Format_RGB16`。`toPanel` 应用方向，最后核对物理帧为 320 × 240。
3. `Device::pixels` 按行复制 RGB565 小端像素。每行 640 字节，每帧 `320 × 240 × 2 = 153600` 字节。
4. `Port::setup` 核对设备描述符、接口 0、接口类 `0xFF` 和 Bulk OUT 端点 `0x01`。首次发送先初始化，亮度变化时发亮度指令。每帧先发控制包，再写入像素块。`Device::packet` 对控制包负载计算 CRC-16/XMODEM。
5. 发现多台匹配设备、官方界面正在运行或写入失败时，检查设备状态再重试。模拟设备会验证帧尺寸并返回模拟结果，不会调用真实 USB 写入。

<a id="config" name="config"></a>

### 10 配置文件与版本迁移

| 存放位置 | 由谁维护 | 主要内容 |
| --- | --- | --- |
| `%LOCALAPPDATA%\DPcool\DPcool\studio.json` | 桌面编辑器 | 格式版本 2，保存草稿、自定义主题、收藏、轮播顺序、上次推送记录及界面偏好 |
| `%LOCALAPPDATA%\DPcool\DPcool\portable.json` | 随界面运行的后台进程 | 格式版本 1，保存便携模式的播放列表、后台偏好和断开状态 |
| `%ProgramFiles%\DPcool\Monitor\display.json` | 已安装的 Windows 服务 | 格式版本 1，独立保存服务模式的播放列表与后台设置。尚未推送或保存设置时，文件可能不存在 |
| `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` 下的 `DPcool` 值 | 当前 Windows 用户 | 登录后启动编辑器的命令。默认使用 `--tray`，选择显示主窗口时省略该参数 |

**如何读配置。** `studio.json` 中 `active` 是当前草稿索引，`drafts` 是按索引保存的页面数组，`favorites` 和 `cycle` 存放索引，`applied` 保存上次已推送的页面副本。`brightness`、`period` 是待推送设置，`sentLight`、`sentPeriod` 记录已发送值。撤销与重做历史只在本次运行中保留，每个主题最多 60 步。

后台文件使用 `display.pages`、`display.light` 和 `display.period` 保存播放内容。`interval` 以毫秒表示，支持 500、1000、2000 和 5000。`hardwareEnabled`、`fallback`、`pump` 分别控制底层采集、官方备用源与水泵通道。启动时只有在已有有效播放列表、`resume` 为真且 `stopped` 为假时才恢复刷新。

**单页 JSON 示例**

下面的自定义页面用横向读数组件显示水泵转速。这是 `Page::load` 接受的页面对象，可出现在 `drafts` 或 `display.pages` 数组中。请勿用这一段覆盖整个配置文件。

```json
{
  "name": "水泵单项",
  "theme": 3,
  "rotation": 0,
  "items": [
    {
      "metric": "fan.pump",
      "style": 5,
      "x": 16,
      "y": 88,
      "w": 288,
      "h": 64,
      "label": "水泵转速",
      "hidden": false,
      "locked": false
    }
  ]
}
```

样式编号 `0～5` 依次为大号读数、进度条、数字与标签、圆环仪表、趋势图和横向读数。坐标原点在当前画布左上角。游戏页还保存 `night`、`vramAlert` 和 `gameClock`。功耗组件的 `tint`、`mid`、`high`、`peak` 控制分档颜色。

`gameClock` 对象的 `date`、`weekday`、`seconds` 和 `year` 均为布尔值，分别控制日期、星期、秒数和年份。只有日期开启时才会显示年份。没有这个对象的旧页面沿用时分格式。编辑器只对未改过的内置游戏草稿启用新默认值，已推送快照和自定义副本保留旧显示方式。

**迁移注意事项**

- 备份布局时，退出编辑器后复制 `studio.json`。需要保留独立后台状态时，另行备份对应后台文件。不要把两种格式互相覆盖。可先用界面选择草稿，再推送到目标运行模式。
- `Studio::restore` 读取旧版格式 1 时，首次写入前会保留 `studio.json.v1.bak`。新增内置主题后，加载器会重新映射旧的自定义主题、收藏和轮播索引。
- 转交源码时请排除个人配置、诊断输出和服务安装目录下的 `owner.sid`。接收者在自己的电脑上安装服务后，由安装程序生成对应身份信息。

<a id="build" name="build"></a>

### 11 构建与部署

普通用户直接使用完整 Windows 运行包即可。以下步骤适用于从源码构建的开发者。

| 组件 | 当前项目要求 |
| --- | --- |
| 原生工具链 | Windows x64、MSVC、C++20、Windows SDK、Visual Studio 桌面 C++ 工具。构建脚本使用 `vcvars64.bat` |
| Qt | [CMake 配置](CMakeLists.txt) 要求 Qt 6.6 或更高版本，当前验证组合为 Qt 6.8.3 MSVC x64。需要 Network、Widgets、Quick、QuickControls2，测试还需要 Test |
| 构建与脚本 | CMake 3.23 或更高版本、Ninja、PowerShell 7（`pwsh.exe`）、`windeployqt.exe` |
| 后台宿主 | .NET Framework 4.8、Visual Studio Roslyn C# 编译器。编译目标为 x64，语言版本为 C# 7.3 |
| 运行环境 | 配套 Qt 文件和 Microsoft Visual C++ x64 运行库。传感器可用性还取决于显卡、主板、驱动和权限 |

从项目根目录打开 PowerShell。下面的命令仅为当前终端设置 Qt 路径，输入本机包含 `bin\qmake.exe` 的 Qt MSVC x64 目录即可。如果脚本无法自动找到 Visual Studio，可先设置 `VSROOT` 指向包含 `VC` 和 `MSBuild` 的安装根目录。

```powershell
$env:QT_ROOT = Read-Host 'Qt MSVC x64 安装目录'
.\build.cmd deploy
if ($LASTEXITCODE -ne 0) { throw '构建或测试失败，请检查上方日志' }
.\dist\DPcool\DPcool.exe --demo
```

[build.cmd](build.cmd) 先配置 CMake，再调用 [service/build.ps1](service/build.ps1) 恢复并校验依赖、编译后台宿主，随后编译原生目标、部署 Qt 运行文件并运行 CTest。省略 `deploy` 时完成构建和测试，增加 `deploy` 时还会生成发布目录。该步骤不会自动安装或更新系统中的服务。

| 环境变量 | 用途 |
| --- | --- |
| `QT_ROOT`、`VSROOT` | 覆盖 Qt 和 Visual Studio 安装路径 |
| `DP_BUILD` | 覆盖默认的 `build\` 构建目录。需要隔离旧缓存时可设为新的可写目录 |
| `DP_DIST` | 覆盖默认的 `dist\DPcool\` 发布目录。上面的启动命令也要相应调整 |
| `DP_PACKAGE_CACHE` | 指向 NuGet 包缓存，默认使用构建目录中的 `nuget-cache\`。缺失的包会尝试联网下载，使用前核对 SHA-256 |

**发布检查。** 将 `DPcool.exe`、`DPcoolService.exe`、`DPcoolRuntime.dll`、配置文件、依赖 DLL、Qt 插件和许可目录一起交付。先从发布目录运行 `--demo` 检查界面，再验证目标机器的后台版本。分享源码时，请保留本文、[README](README.md)、`docs/images/` 和源码之间的目录关系。部署脚本只会把 README 复制到运行包中，本文和配图随源码分发。

<a id="extend" name="extend"></a>

### 12 二次开发从哪里开始

| 目标 | 修改顺序 | 最小验证范围 |
| --- | --- | --- |
| 新增普通主题 | 在 [layout.h](src/layout.h) 扩展 `Theme`，同步 `themeNames`、`preset` 或 `expanded`。在 [render.cpp](src/render.cpp) 添加配色和绘制逻辑，检查 `Studio::ui` 的主题列表 | 原主题编号不变，四个方向均可用。检查主题库、保存恢复、缩略图和旧自定义主题迁移 |
| 新增游戏布局 | 检查 `gameTheme` 的枚举范围、`gameIds` 和 [game.cpp](src/game.cpp) 中的 `gamePreset`、`paintGameCell`。保留槽位身份和末尾两个底栏槽位约定 | 改参数、重排、删除、切换日夜、显存阈值两侧与缺失值都能正确显示 |
| 新增指标 | 在 `catalog` 声明唯一键、单位、量程和精度，在 [sensors.cpp](src/sensors.cpp)、[Hardware.cs](service/Hardware.cs) 或 [frames.cpp](src/frames.cpp) 补采集逻辑与来源，再给 `example` 添加演示值 | 同时核对诊断页、真实读数、模拟数据、断开后的“—”和已有配置 |
| 新增组件样式 | 扩展 `Style`、`styleNames` 和绘制分支。检查 `Page::load` 校验范围、`Page::arrange` 的宽高偏好及属性面板 | 极小尺寸、长标签、零值、缺项、复制、锁定、隐藏、撤销和旋转 |
| 修改桌面交互 | 先找对应 QML 面板，再检查 `Studio` 的 `Q_PROPERTY`、`Q_INVOKABLE` 和更新信号。新增 QML 文件时登记在 `DPCOOL_QML` | 点击、键盘、滚动、不同窗口宽度和离屏启动 |
| 修改后台命令 | 对照 `Monitor::request`、`Host.Exchange` 和 `Runtime::exchange`，定义字段、校验、错误返回和旧版行为 | 只读模式、无效请求、进程重启、断开和失败时保留旧快照 |
| 适配其他设备 | 先核对硬件 ID、驱动、接口、像素格式与已知协议。把新型号差异隔离到设备实现，同时检查布局尺寸和旋转逻辑 | 先验证枚举、模拟帧和字节序，再在明确匹配的设备上单独做实屏验证 |

**怎样从采集端追踪到屏幕上的“剩余显存”？** 从 `catalog` 搜索 `gpu.free`，就能找到显示名称、单位和小数位。在 `Nvidia::collect` 中确认空闲字节如何换算为 GB，再沿 `Runtime::sample`、`Studio::handleReply` 查看数值与来源。最后在 `game.cpp` 检查底栏绘制。黄色提示取决于 `gpu.mem` 与页面 `vramAlert` 的比较，因此测试时要同时改变占比和剩余量。

> **兼容性约定。** 保持既有指标键、主题编号和样式编号稳定。`gameTheme` 用编号区间识别游戏布局，增加普通主题时要一并检查区间上界。`example` 的部分模拟值按指标顺序填充，修改目录顺序后要检查映射。新增 C++ 实现文件时，按需要将其加入 `dp_core` 与 `DPcoolRuntime` 的源文件列表。

<a id="verify" name="verify"></a>

### 13 测试与验证边界

在使用默认构建目录完成编译后，可从项目根目录单独重跑测试。

```powershell
ctest --test-dir .\build --output-on-failure
```

| 入口 | 覆盖范围 |
| --- | --- |
| `core` · [tests/core.cpp](tests/core.cpp) | 模板与旋转、像素序、控制包、编辑和撤销、功耗、帧间隔、旧版迁移、推送隔离与管道通信 |
| `layer_interactions` · [tests/layers.cpp](tests/layers.cpp) | 在实际 QML 控件上检查删除、菜单、锁定、排序、长列表、游戏设置与空画布 |
| `service` · [tests/service.ps1](tests/service.ps1) | 隔离的模拟后台和临时配置，检查请求校验、无客户端轮播、重启恢复及手动断开 |
| `ui` · [src/main.cpp](src/main.cpp) | 以 `--smoke` 和离屏平台启动界面，生成编辑器、布局、设置和诊断截图，并检查模拟推送 |
| 手动目标 `dp_frame_probe` · [tests/frames_live.cpp](tests/frames_live.cpp) | 创建隐藏的 Direct3D 11 测试窗口，对照实际提交速率与采集结果。此项独立于默认四组测试 |

**只读排查。** 在发布目录中选择与当前运行方式相符的命令。第一条启动只读采集进程，第二条只查询已安装服务。诊断会在指定目录写入 `probe.json` 和截图，不推送画面。转发诊断文件前，请检查其中的设备和进程信息。

```powershell
.\DPcool.exe --probe .\probe-local -platform offscreen
.\DPcool.exe --probe .\probe-service --service-status -platform offscreen
```

**核对游戏帧率。** 在已配置 MSVC 环境的终端中，从项目根目录构建手动目标。以下示例使用已运行的 0.5 后台，省略 `--service-status` 时由测试程序自行启动临时 ETW 会话，需要相应权限。

```powershell
cmake --build .\build --target dp_frame_probe
.\build\dp_frame_probe.exe --service-status
```

**0.5.1 顶栏回归测试**

`core` 覆盖三套主题、四种屏幕方向、时钟开关组合、跨年、闰日、旧配置和独立预览刷新。`layer_interactions` 操作实际开关并检查窄窗口。`service` 使用模拟设备验证 5 秒采样时逐秒刷新、关闭秒数、重启恢复和断开后保持停止。

**0.5.0 验证记录**

| 状态 | 依据与范围 |
| --- | --- |
| 通过 | 此版本的四组 CTest 全部通过。已检查三套游戏布局的四种方向、页面序列化和模拟推送 |
| 本机已验证 | 测试机识别到一台匹配设备，关闭官方备用源时读到 28 个常规指标。另用 Direct3D 11 测试窗口核对了 FPS、1% Low 与帧时间，包括经已安装服务读取 |
| 仍需实测 | 真屏点亮、色彩与方向、长时间刷新和断线重连。不同显卡、主板、驱动、游戏及渲染 API 上的读数可用性需分别确认 |

<a id="licenses" name="licenses"></a>

### 14 第三方依赖与分发

版本号以本项目锁定记录为准。查依赖时，可先看 [packages.lock.json](service/packages.lock.json) 中的包名、版本、程序集入口和 SHA-256，再查 [NOTICES.txt](service/NOTICES.txt) 中的来源与许可说明。

| 依赖 | 在项目中的用途与查阅位置 |
| --- | --- |
| Qt 6 | 桌面界面、绘图、配置和本地通信。项目动态链接 Qt。部署脚本在本机 Qt 安装提供相应文本时复制到 `licenses/`，分发前检查实际目录 |
| LibreHardwareMonitorLib 0.9.6 | CPU、主板和存储传感器。与 DiskInfoToolkit 1.1.2、RAMSPDToolkit-NDD 1.4.2、BlackSharp.Core 1.0.7 的来源一起记录在第三方声明中。见 [MPL 2.0 文本](service/MPL-2.0.txt) |
| HidSharp 2.6.4 与 `System.*` 组件 | 后台程序集依赖。查看发布目录 `licenses/monitor/` 中随包提取的许可与第三方声明 |
| Windows、显卡及底层驱动 | WinUSB、Windows ETW、NVML 和可能需要的 PawnIO 依赖目标机器环境。DPcool 不捆绑或替换内核驱动 |
| 可选官方备用源 | 在本机读取官方服务提供的数据，按需加载其目录下的 ZeroMQ 库。默认关闭，发布包不复制厂商二进制文件 |

当前源码根目录没有单独的项目级 `LICENSE` 文件。第三方许可文本说明各自组件的授权范围。对外发布或复用 DPcool 自身代码前，请向项目维护者确认授权范围。

[返回阅读导航](#guide) · [查看使用说明](README.md)
