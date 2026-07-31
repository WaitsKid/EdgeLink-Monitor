# EdgeLink Monitor

这是我使用 **Qt Quick、C++ 和 ESP32** 完成的一套工业设备通信监控上位机。电脑端负责设备连接、数据采集、远程控制、实时曲线和历史记录；ESP32 端连接 DHT11、继电器与 ST7789 屏幕，并提供串口、自定义 TCP、UDP 和 Modbus TCP 通信。

我做这个项目的重点不是堆页面，而是把真实开发板从接线、烧录、协议设计一直联调到 Qt 客户端。串口用于首次配置和本地维护，设备联网后可以通过 TCP、UDP 与 Modbus TCP 完成数据采集和控制。

## 运行截图

| 串口维护 | TCP 通信 |
|---|---|
| ![串口维护](screenshots/SerialPort.png) | ![TCP 通信](screenshots/TcpConnect.png) |

| UDP 设备发现 | Modbus TCP |
|---|---|
| ![UDP 设备发现](screenshots/UdpSearch.png) | ![Modbus TCP](screenshots/ModbusProtocol.png) |

### 实时监控与历史记录

![实时监控与历史记录](screenshots/SQliteTem.png)

## 我完成的功能

- **串口维护**：枚举并连接串口，读取温湿度、控制继电器、配置 Wi-Fi，并记录收发日志。
- **TCP 长连接**：实现心跳检测、自动重连、请求队列、超时处理、有限重试和响应匹配。
- **UDP 设备发现**：通过局域网广播发现设备，显示设备信息，并支持 RTT 测试和传感器快照。
- **Modbus TCP**：支持 FC01、FC02、FC03、FC04、FC05、FC06，完成线圈、离散输入、输入寄存器和保持寄存器映射。
- **监控与存储**：使用 Qt Charts 显示实时温湿度曲线，使用 SQLite 保存最近一小时数据、报警记录和阈值设置。
- **设备端 HMI**：ST7789 显示设备概览、网络、报警和诊断页面，页面可由 Qt 客户端或 Modbus 寄存器切换。
- **通信诊断**：统计 TCP 请求、成功率、往返时间和重连次数，并验证连接中断后的恢复过程。

## 硬件连接

| 模块 | 连接方式 |
|---|---|
| ESP32 | ESP32 Dev Module / CP2102 USB 串口 |
| DHT11 | DATA → GPIO4 |
| 继电器 | IN → GPIO26，仅用于低压测试 |
| ST7789 SCK | GPIO18 |
| ST7789 MOSI | GPIO23 |
| ST7789 CS | GPIO25 |
| ST7789 DC | GPIO27 |
| ST7789 RST | GPIO33 |
| ST7789 BL | GPIO32 |

完整接线说明见 [`docs/hardware-wiring.md`](docs/hardware-wiring.md)。

## 通信链路

```text
Qt 上位机
├─ Serial 115200：首次配置、本地维护、传感器与继电器控制
├─ TCP 5000：长连接、心跳、请求队列和远程控制
├─ UDP 5001：局域网发现、RTT 和传感器快照
└─ Modbus TCP 502：寄存器采集与写入

ESP32
├─ DHT11：温湿度采集
├─ Relay：开关量输出
└─ ST7789：本地设备状态显示
```

命令格式和 Modbus 地址见 [`docs/protocol-reference.md`](docs/protocol-reference.md)。

## 技术栈

- Qt 6.9.1 / Qt Quick / QML
- C++17 / CMake
- Qt SerialPort / Network / SerialBus / Sql / Charts
- SQLite
- ESP32 Arduino Core
- Adafruit DHT / GFX / ST7735 and ST7789 Library

C++ 后端通过 `QML_SINGLETON` 和 `QML_NAMED_ELEMENT` 提供给 QML 使用。QML 负责界面与交互，串口、Socket、Modbus、数据存储和统计逻辑放在 C++ 中。

## 项目目录

```text
EdgeLink-Monitor/
├─ Backend/                  # 串口、TCP、UDP、Modbus 与遥测管理
├─ Components/               # 可复用 QML 组件
├─ Pages/                    # 通信与监控页面
├─ firmware/EdgeLinkDevice/  # ESP32 固件
├─ docs/                     # 接线、协议与联调说明
├─ screenshots/              # 项目运行截图
├─ CMakeLists.txt
├─ Main.qml
└─ main.cpp
```

## 构建 Qt 客户端

项目开发环境为 Qt 6.9.1 MinGW 64-bit。使用 Qt Creator 打开根目录的 `CMakeLists.txt`，并确认 Kit 包含以下模块：

```text
Quick Widgets Charts SerialPort Network Sql SerialBus
```

也可以使用命令行构建：

```bash
cmake -S . -B build
cmake --build build --config Release
```

SQLite 数据库会在程序首次运行时自动创建，保存位置通过 `QStandardPaths::AppDataLocation` 获取。

## 烧录 ESP32 固件

固件路径：

```text
firmware/EdgeLinkDevice/EdgeLinkDevice.ino
```

Arduino IDE 选择：

```text
Board: ESP32 Dev Module
Upload Speed: 115200
Port: CP2102 对应串口
```

需要安装：

- Adafruit DHT sensor library
- Adafruit GFX Library
- Adafruit ST7735 and ST7789 Library

烧录后先在 **Serial** 页面连接设备并配置 Wi-Fi。ESP32 联网后会启动 TCP 5000、UDP 5001 和 Modbus TCP 502。

## 使用顺序

1. 按接线表连接 DHT11、继电器和 ST7789，再通过 USB 连接 ESP32。
2. 烧录固件，在 Qt 客户端中选择对应 COM 口和 115200 波特率。
3. 在 Serial 页面确认传感器与继电器正常，再写入 Wi-Fi 名称和密码。
4. 从设备返回信息中取得 IP，测试 TCP、UDP 和 Modbus TCP。
5. 在 Monitor 页面查看曲线、历史记录和报警。

联调检查项见 [`docs/test-checklist.md`](docs/test-checklist.md)。

## 项目说明

这个项目用于学习 Qt 上位机通信和真实硬件联调，不是工业现场成品。继电器仅用于低压测试，不能直接接入 220V；DHT11 的精度和采样速度也不适合高精度测量。项目未实现账号权限、远程云服务或工业安全认证。
