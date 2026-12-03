# Waveshare ESP32-S3-ePaper-1.69-ER2

[中文](README_ZH.md)

The ESP32-S3-ePaper-1.69-ER2 pairs an ESP32-S3 with a 1.69-inch, 400 × 400 six-color e-paper display. It has 32 MB Flash, 8 MB PSRAM, 2.4 GHz Wi-Fi, and Bluetooth 5 (LE). Onboard peripherals include a QMI8658 six-axis motion sensor, a PCF85063 RTC, a microphone and speaker, a Micro SD card slot, and an AXP2101 with a 3.7 V lithium battery charging interface.

- [Purchase link](https://www.waveshare.com/ESP32-S3-ePaper-1.69-ER2.htm)
- [Product documentation](https://docs.waveshare.com/ESP32-S3-ePaper-1.69-ER2)

<img src="assets/ESP32-S3-ePaper-1.69-ER2-1.webp" alt="Waveshare ESP32-S3-ePaper-1.69-ER2" width="500">

## Repository Structure

This repository provides sample programs, factory firmware, and hardware design files for the ESP32-S3-ePaper-1.69-ER2.

```text
.
|-- Example/
|   |-- Arduino_3.2.0/    # Arduino examples and libraries
|   |-- ESP-IDF_6.0.2/    # ESP-IDF peripheral and e-paper examples
|   `-- xiaozhi/          # XiaoZhi AI voice example and SD card resources
|-- Firmware/             # Pre-built factory firmware (.bin)
|-- Hardware/             # Hardware Schematic and Structural Drawings
|-- README.md             # English documentation
`-- README_ZH.md          # Chinese documentation
```

## Examples

The Arduino examples cover the RTC, motion sensor, audio, e-paper display, and SD photo playback. The ESP-IDF 6.0.2 examples cover AXP2101 battery readings, RTC, motion sensor, SD card access, audio, and e-paper refresh.

The [`Example/XiaoZhi`](Example/xiaozhi) directory contains the xiaozhi AI voice application and its SD card resources.

## Getting started

Use Arduino ESP32 core 3.2.0 for the Arduino examples, or ESP-IDF 6.0.2 for the numbered IDF examples. Prebuilt firmware is available in [Firmware](Firmware). See the [product documentation](https://docs.waveshare.com/ESP32-S3-ePaper-1.69-ER2/) for setup and flashing instructions.

## Issues and support

Open an [issue](https://github.com/waveshareteam/ESP32-S3-ePaper-1.69-ER2/issues) with details, or contact Waveshare support with your order number.
