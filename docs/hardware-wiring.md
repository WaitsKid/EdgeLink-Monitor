# 硬件接线

我使用 ESP32 Dev Module 作为设备端，通过 CP2102 USB 串口与电脑连接。下面的引脚和固件中的 `DeviceConfig` 保持一致。

## DHT11

| DHT11 | ESP32 |
|---|---|
| VCC | 3.3V |
| DATA | GPIO4 |
| GND | GND |

部分 DHT11 模块已经带上拉电阻；裸传感器需要在 VCC 和 DATA 之间增加合适的上拉电阻。

## 继电器模块

| 继电器 | ESP32 |
|---|---|
| VCC | 按模块要求接 5V 或 3.3V |
| IN | GPIO26 |
| GND | GND |

固件按高电平有效处理。我的联调只观察继电器动作和指示灯，蓝色接线端子不接市电负载。

## ST7789 240×240

| ST7789 | ESP32 |
|---|---|
| VCC | 3.3V |
| GND | GND |
| SCL / SCK | GPIO18 |
| SDA / MOSI | GPIO23 |
| CS | GPIO25 |
| DC | GPIO27 |
| RST | GPIO33 |
| BL / BLK | GPIO32 |

不同厂家的屏幕模块可能使用不同丝印，接线前应确认模块是否允许 5V 供电。

## USB 与网络

- USB 串口波特率：`115200`
- TCP：`5000`
- UDP：`5001`
- Modbus TCP：`502`
- Modbus Unit ID：`1`

电脑与 ESP32 需要在同一局域网中，Windows 防火墙应允许 Qt 程序进行专用网络通信。
