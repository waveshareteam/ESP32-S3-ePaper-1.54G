# Waveshare ESP32-S3-ePaper-1.69-ER2

[English](README.md)

ESP32-S3-ePaper-1.69-ER2 搭载 ESP32-S3 和 1.69 英寸 400 × 400 六色墨水屏，集成 32 MB Flash 和 8 MB PSRAM，支持 2.4 GHz Wi-Fi 和蓝牙 5 (LE)。板载 QMI8658 六轴传感器、PCF85063 实时时钟、麦克风、扬声器、Micro SD 卡槽和 AXP2101 电源管理芯片，支持 3.7 V 锂电池充电。

- [购买链接](https://www.waveshare.net/shop/ESP32-S3-ePaper-1.69-ER2.htm)
- [产品文档](https://docs.waveshare.net/ESP32-S3-ePaper-1.69-ER2/)

<img src="assets/ESP32-S3-ePaper-1.69-ER2-1.webp" alt="微雪 ESP32-S3-ePaper-1.69-ER2" width="500">

## 仓库结构

本仓库提供 ESP32-S3-ePaper-1.69-ER2 的示例程序、出厂固件和硬件设计文件。

```text
.
|-- Example/
|   |-- Arduino_3.2.0/    # Arduino 示例程序及依赖库
|   |-- ESP-IDF_6.0.2    # ESP-IDF 外设与墨水屏示例程序
|   `-- xiaozhi/          # 小智 AI 语音示例及 SD 卡资源
|-- Firmware/             # 预编译出厂固件（.bin）
|-- Hardware/             # 硬件原理图与结构尺寸资料
|-- README.md             # 英文说明
`-- README_ZH.md          # 中文说明

## 示例程序

Arduino 例程包含 RTC、六轴传感器、音频、墨水屏和 SD 卡图片显示。ESP-IDF 6.0.2 例程包含 AXP2101 电池读取、RTC、六轴传感器、SD 卡读写、音频和墨水屏刷新。

[`Example/xiaozhi`](Example/xiaozhi) 目录包含小智 AI 语音应用及其 SD 卡资源。

## 快速开始

Arduino 例程使用 ESP32 Arduino 核心 3.2.0，编号 IDF 例程使用 ESP-IDF 6.0.2。预编译固件位于 [Firmware](Firmware)。环境搭建和烧录步骤请参阅[产品文档](https://docs.waveshare.net/ESP32-S3-ePaper-1.69-ER2/)。

## 问题与支持

请提交 [Issue](https://github.com/waveshareteam/ESP32-S3-ePaper-1.69-ER2/issues) 并提供详细信息，或凭订单号联系微雪技术支持。
