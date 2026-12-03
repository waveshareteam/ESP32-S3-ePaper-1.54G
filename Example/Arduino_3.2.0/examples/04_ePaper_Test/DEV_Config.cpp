#include "DEV_Config.h"
#include <Wire.h>

namespace {
constexpr uint8_t AXP2101_ADDRESS = 0x34;
constexpr uint8_t ALDO_ENABLE_REG = 0x90;
constexpr uint8_t ALDO2_VOLTAGE_REG = 0x93;
constexpr uint8_t ALDO2_ENABLE = 1 << 1;
constexpr uint8_t ALDO2_3300_MV = (3300 - 500) / 100;

bool updatePowerRegister(uint8_t reg, uint8_t mask, uint8_t value)
{
    Wire.beginTransmission(AXP2101_ADDRESS);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 ||
        Wire.requestFrom(AXP2101_ADDRESS, uint8_t{1}) != 1) {
        return false;
    }

    const uint8_t current = Wire.read();
    Wire.beginTransmission(AXP2101_ADDRESS);
    Wire.write(reg);
    Wire.write((current & ~mask) | (value & mask));
    return Wire.endTransmission() == 0;
}
}

void DEV_Module_Init()
{
    Serial.begin(115200);
    Wire.begin(18, 17, 100000);
    pinMode(EPD_BUSY_PIN, INPUT_PULLUP);

    const uint8_t outputs[] = {
        EPD_RST_PIN, EPD_DC_PIN, EPD_CS0_PIN, EPD_CS1_PIN,
        EPD_SCLK_PIN, EPD_MOSI_PIN, EPD_MS_PIN,
    };
    for (uint8_t pin : outputs) {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
    }
}

bool DEV_EpaperPower(bool enabled)
{
    if (enabled && !updatePowerRegister(ALDO2_VOLTAGE_REG, 0x1F, ALDO2_3300_MV)) {
        return false;
    }
    return updatePowerRegister(ALDO_ENABLE_REG, ALDO2_ENABLE, enabled ? ALDO2_ENABLE : 0);
}

void DEV_SPI_SendData(UBYTE data)
{
    for (int i = 0; i < 8; ++i) {
        digitalWrite(EPD_MOSI_PIN, data & 0x80 ? HIGH : LOW);
        digitalWrite(EPD_SCLK_PIN, HIGH);
        digitalWrite(EPD_SCLK_PIN, LOW);
        data <<= 1;
    }
}

UBYTE DEV_SPI_ReadData()
{
    UBYTE data = 0;
    pinMode(EPD_MOSI_PIN, INPUT);
    for (int i = 0; i < 8; ++i) {
        data = (data << 1) | digitalRead(EPD_MOSI_PIN);
        digitalWrite(EPD_SCLK_PIN, HIGH);
        digitalWrite(EPD_SCLK_PIN, LOW);
    }
    pinMode(EPD_MOSI_PIN, OUTPUT);
    return data;
}