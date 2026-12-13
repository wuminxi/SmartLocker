# SmartLocker · 智能快递柜状态监控与管理系统

> 2026 秋季学期《Qt 应用程序开发》课程设计 · 第 33 题（物联网通信方向）
> 吴敏希 · 2024414290132 · 24 软件工程 2 班

SmartLocker 是一套"主机端监控软件 + 柜机端模拟器"的物联网通信系统。柜机（真实 ESP32 或
本仓库提供的模拟器）通过 **TCP + JSON** 与监控端交互，监控端负责柜机接入、格口状态机、
取件码验证、开柜命令下发与超时应答、异常事件告警与统计。

课程设计材料明确要求"软件模拟必须通过通信接口交互，不得在界面控件里直接写随机数"，
因此本项目的模拟器是一个**独立可执行程序**，与监控端走真实 socket，协议报文可在双方的
收发日志中逐条核对。

---

## 1. 功能概览

| 编号 | 功能 | 说明 |
| --- | --- | --- |
| F1 | 柜机接入与心跳 | 柜机注册上报型号/位置/格口数；心跳 15 s 未达判离线 |
| F2 | 格口状态机 | `idle → occupied → open → idle`，另有 `fault` 故障态；状态变化落库 |
| F3 | 存件与取件码 | 存件生成 6 位取件码（去除易混字符），取件码校验后定位柜机与格口 |
| F4 | 开柜命令闭环 | 下发 `cmd/open_door`，柜机回 `cmd_ack`；3 s 超时重试 1 次，仍无应答判超时 |
| F5 | 异常与告警 | 柜门开启 60 s 未关、门卡阻、命令超时、非法报文、重复报文、设备离线 |
| F6 | 统计与导出 | 格口占用饼图、开柜时段柱状图、事件/命令/通信日志可导出 CSV |
| F7 | 故障注入（模拟器） | 网络延迟、丢包、忽略开柜命令、指定格口卡阻 |

## 2. 技术栈与 Qt 模块

- Qt 6.11.2（MinGW 13.1 64-bit）、CMake 3.21+、C++17
- **Qt Core / Gui / Widgets**：界面与事件驱动
- **Qt Network**：`QTcpServer`/`QTcpSocket` + 独立线程（`QThread` + worker 对象）
- **Qt Sql（SQLite）**：设备、格口、事件、命令、通信日志五张表
- **Model/View**：五个 `QAbstractTableModel` 驱动 `QTableView`
- **Qt Charts**：饼图与柱状图
- **Qt Test**：协议单元测试 + 业务层集成测试（共 19 个用例）

## 3. 目录结构

```
SmartLocker/
├─ CMakeLists.txt            顶层构建
├─ src/
│  ├─ core/                  协议、数据库、模型、业务层
│  │  ├─ protocol.{h,cpp}        报文封装/解析/校验
│  │  ├─ database.{h,cpp}        SQLite 数据访问
│  │  ├─ devicemodel / lockermodel / eventmodel / logmodel / commandmodel
│  │  └─ lockerservice.{h,cpp}   状态机、取件码、命令与超时、心跳
│  ├─ net/
│  │  ├─ serverworker.{h,cpp}    TCP 监听（运行于工作线程）
│  │  └─ clientsession.{h,cpp}   单连接会话与断帧
│  └─ ui/                    主窗口与六个页面
├─ simulator/                独立柜机模拟器（另一可执行文件）
├─ tests/                    TestProtocol / TestService
├─ docs/                     架构、协议、测试用例说明
└─ data/                     运行时生成的 smartlocker.db
```

## 4. 构建与运行

环境变量需包含 Qt 与 MinGW 的 `bin`：

```powershell
$env:PATH = "C:\Qt\6.11.2\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;" + $env:PATH
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="C:\Qt\6.11.2\mingw_64"
cmake --build build
```

运行顺序：

1. 启动 `build/src/SmartLocker.exe`（默认监听 9100，状态栏会提示"TCP 服务已启动"）。
2. 启动 `build/simulator/LockerSimulator.exe`，点"全部连接"；
   或将同目录 `simulator.ini` 中 `autoConnect` 改为 `true`，启动即自动连接。
3. 监控端"运行总览"出现两台柜机、状态"在线"，即可演示格口状态、取件开柜与事件告警。

Release 发布包用 `windeployqt` 补齐依赖：

```powershell
windeployqt --release --no-translations build/src/SmartLocker.exe
windeployqt --release --no-translations build/simulator/LockerSimulator.exe
```

## 5. 测试

```powershell
build/tests/TestProtocol.exe -o result.txt,txt    # 13 项协议用例
build/tests/TestService.exe  -o service.txt,txt   # 6 项业务层用例（含通信异常）
```

当前结果：协议 11 例 + 业务层 6 例，**17 个用例全部通过**（测试框架另行统计 init/cleanup）。
用例清单见 `docs/testcases.md`。

## 6. Git 迭代说明

提交按"一个功能一次提交"组织，从工程骨架到界面、模拟器、测试逐层递进，可直接用
`git log --oneline` 观察迭代过程：

```
feat(protocol) → test(protocol) → feat(db) → feat(model)×4 → feat(net)×2
→ feat(service) → feat(ui)×8 → feat(sim)×2 → feat(sim) 配置自动连接
→ fix(service,ui) 缺陷修复 → test(service) 集成测试
```

## 7. AI 编码工具使用记录

详见课程设计报告第四章，摘要如下（Prompt 记录 3 条、问题分析 2 个）：

1. Prompt："用 Qt6 + CMake 搭建一个 TCP 服务端，把监听放在独立线程，主线程只处理界面" —— 产出
   `ServerWorker` + `ClientSession` 的线程模型。
2. Prompt："设计一套柜机与主机之间的 JSON 协议，要有 device_id/msg_type/timestamp/seq/payload，
   控制命令要有应答" —— 产出 `protocol.h` 与 13 项协议单测。
3. Prompt："帮我检查为什么界面拿到的 service 指针是空的" —— 定位到 `MainWindow` 构造顺序问题。

问题分析 1：`LockerService` 中 `QString::arg(int, QString)` 使用了不存在的重载，编译期报错，
改为链式两次 `.arg()`；问题分析 2：重建格口网格时对同一批按钮既 `deleteLater()` 又 `delete`，
运行期崩溃，改为只 `takeAt()` 后统一释放。

## 8. 已知限制

- 柜机端为软件模拟器，未接入真实硬件；协议字段已预留 `firmware`，便于替换为 ESP32 实现。
- 单实例监控端，未做多主机集群与权限体系。
