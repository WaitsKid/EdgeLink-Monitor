# 通信协议

Qt 客户端和 ESP32 固件使用以换行结尾的文本命令完成串口和自定义 TCP 通信。UDP 用于发现与快照，Modbus TCP 使用标准 MBAP 帧。

## 串口 / TCP 文本命令

| 命令 | 作用 | 典型响应 |
|---|---|---|
| `PING` | 连通性测试 | `PONG` |
| `STATUS` | 读取设备状态 | `STATUS:ONLINE;...` |
| `DEVICE_INFO` | 读取设备信息 | `DEVICE:ESP32-WROOM-32;...` |
| `READ_SENSOR` | 单次读取 DHT11 | `SENSOR:TEMP=...;HUM=...` |
| `SENSOR_STREAM_ON` | 开启 2 秒周期推送 | `SENSOR_STREAM:ON` |
| `SENSOR_STREAM_OFF` | 停止周期推送 | `SENSOR_STREAM:OFF` |
| `RELAY_ON` | 打开继电器 | `RELAY:ON` |
| `RELAY_OFF` | 关闭继电器 | `RELAY:OFF` |
| `RELAY_TOGGLE` | 切换继电器 | `RELAY:ON/OFF` |
| `RELAY_STATUS` | 查询继电器 | `RELAY:ON/OFF` |
| `DISPLAY_STATUS` | 读取屏幕状态 | `DISPLAY:...` |
| `DISPLAY_PAGE:OVERVIEW` | 切换概览页 | `DISPLAY:...` |
| `DISPLAY_PAGE:NETWORK` | 切换网络页 | `DISPLAY:...` |
| `DISPLAY_PAGE:ALARM` | 切换报警页 | `DISPLAY:...` |
| `DISPLAY_PAGE:DIAGNOSTICS` | 切换诊断页 | `DISPLAY:...` |
| `DISPLAY_AUTO:ON/OFF` | 开关自动轮播 | `DISPLAY:...` |
| `DISPLAY_BACKLIGHT:ON/OFF` | 控制背光 | `DISPLAY:...` |
| `ALARM_TEMP:<value>` | 设置温度阈值 | `ALARM:CONFIG;...` |
| `ALARM_HUM:<value>` | 设置湿度阈值 | `ALARM:CONFIG;...` |
| `ALARM_STATUS` | 读取报警状态 | `ALARM:...` |

Wi-Fi 配置仅允许通过串口执行：

```text
WIFI_SSID:<ssid>
WIFI_PASSWORD:<password>
WIFI_CONNECT
WIFI_STATUS
WIFI_DISCONNECT
WIFI_FORGET
```

## UDP

- 端口：`5001`
- 用途：设备广播发现、Ping/Pong、传感器快照
- Qt 页面会记录发现设备、来源地址、RTT、温湿度和在线时间

## Modbus TCP

- 端口：`502`
- Unit ID：`1`
- 支持功能码：`FC01`、`FC02`、`FC03`、`FC04`、`FC05`、`FC06`

### Coils

| 标准地址 | 协议偏移 | 数据 | 读写 |
|---|---:|---|---|
| 00001 | 0 | 继电器 | 读写 |
| 00002 | 1 | ST7789 自动轮播 | 读写 |
| 00003 | 2 | ST7789 背光 | 读写 |

### Discrete Inputs

| 标准地址 | 协议偏移 | 数据 |
|---|---:|---|
| 10001 | 0 | 温度高报警 |
| 10002 | 1 | 湿度高报警 |
| 10003 | 2 | DHT11 故障 |
| 10004 | 3 | Wi-Fi 在线 |

### Input Registers

| 标准地址 | 协议偏移 | 数据 |
|---|---:|---|
| 30001 | 0 | 温度 ×10，有符号 16 位 |
| 30002 | 1 | 湿度 ×10 |
| 30003 | 2 | RSSI，有符号 16 位 |
| 30004 | 3 | Uptime 高 16 位 |
| 30005 | 4 | Uptime 低 16 位 |
| 30006 | 5 | 状态位：传感器 / Wi-Fi / 报警 |

### Holding Registers

| 标准地址 | 协议偏移 | 数据 | 读写 |
|---|---:|---|---|
| 40001 | 0 | 温度报警阈值 ×10 | 读写 |
| 40002 | 1 | 湿度报警阈值 ×10 | 读写 |
| 40003 | 2 | ST7789 页面：0～3 | 读写 |

页面值：`0=OVERVIEW`、`1=NETWORK`、`2=ALARM`、`3=DIAGNOSTICS`。存在活动报警时，固件会锁定报警页，拒绝切换到其他页面。
