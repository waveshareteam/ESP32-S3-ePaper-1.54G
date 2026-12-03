#include "AudioBoard.h"

#include <Arduino.h>
#include "driver/i2c_master.h"
#include "src/codec_board/codec_board.h"
#include "src/codec_board/codec_init.h"

constexpr int MICROPHONE_GAIN = 80;

static esp_err_t configureAudioPower(i2c_master_dev_handle_t pmu) {
  constexpr uint8_t CHIP_ID_REGISTER = 0x03;
  constexpr uint8_t AXP2101_CHIP_ID = 0x4a;
  constexpr uint8_t LDO_ENABLE_REGISTER = 0x90;
  constexpr uint8_t ALDO1_VOLTAGE_REGISTER = 0x92;
  constexpr uint8_t ALDO1_ENABLE = 0x01;
  constexpr uint8_t ALDO1_3300_MV = (3300 - 500) / 100;
  constexpr int TIMEOUT_MS = 100;

  uint8_t value;
  uint8_t reg = CHIP_ID_REGISTER;
  esp_err_t result = i2c_master_transmit_receive(pmu, &reg, 1, &value, 1, TIMEOUT_MS);
  if (result != ESP_OK) return result;
  if (value != AXP2101_CHIP_ID) return ESP_ERR_INVALID_RESPONSE;

  reg = ALDO1_VOLTAGE_REGISTER;
  result = i2c_master_transmit_receive(pmu, &reg, 1, &value, 1, TIMEOUT_MS);
  if (result != ESP_OK) return result;
  uint8_t voltage[] = {reg, uint8_t((value & 0xe0) | ALDO1_3300_MV)};
  result = i2c_master_transmit(pmu, voltage, sizeof(voltage), TIMEOUT_MS);
  if (result != ESP_OK) return result;

  reg = LDO_ENABLE_REGISTER;
  result = i2c_master_transmit_receive(pmu, &reg, 1, &value, 1, TIMEOUT_MS);
  if (result != ESP_OK) return result;
  uint8_t enable[] = {reg, uint8_t(value | ALDO1_ENABLE)};
  return i2c_master_transmit(pmu, enable, sizeof(enable), TIMEOUT_MS);
}

static esp_err_t enableAudioPower() {
  auto bus = static_cast<i2c_master_bus_handle_t>(get_i2c_bus_handle(0));
  if (bus == nullptr) return ESP_ERR_INVALID_STATE;

  i2c_device_config_t config = {};
  config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  config.device_address = 0x34;
  config.scl_speed_hz = 100000;
  i2c_master_dev_handle_t pmu;
  esp_err_t result = i2c_master_bus_add_device(bus, &config, &pmu);
  if (result != ESP_OK) return result;

  result = configureAudioPower(pmu);
  esp_err_t removal = i2c_master_bus_rm_device(pmu);
  return result == ESP_OK ? removal : result;
}

bool checkAudioResult(const char *operation, int result) {
  if (result == ESP_CODEC_DEV_OK) return true;
  Serial.printf("%s failed (%d)\n", operation, result);
  return false;
}

bool initAudioBoard(esp_codec_dev_handle_t &speaker, esp_codec_dev_handle_t &microphone) {
  set_codec_board_type("S3_ePaper_1_69");
  if (!checkAudioResult("I2C init", init_i2c(0))) return false;
  if (!checkAudioResult("AXP2101 audio power", enableAudioPower())) return false;
  delay(20);

  codec_init_cfg_t config = {};
  config.in_mode = CODEC_I2S_MODE_STD;
  config.out_mode = CODEC_I2S_MODE_STD;
  if (!checkAudioResult("Codec init", init_codec(&config))) return false;
  speaker = get_playback_handle();
  microphone = get_record_handle();
  if (speaker == nullptr || microphone == nullptr) {
    Serial.println("Speaker or microphone unavailable");
    return false;
  }

  esp_codec_dev_sample_info_t format = {};
  format.sample_rate = AUDIO_SAMPLE_RATE;
  format.channel = AUDIO_CHANNELS;
  format.bits_per_sample = AUDIO_BITS_PER_SAMPLE;
  return checkAudioResult("Speaker open", esp_codec_dev_open(speaker, &format)) &&
         checkAudioResult("Microphone open", esp_codec_dev_open(microphone, &format)) &&
         checkAudioResult("Microphone gain", esp_codec_dev_set_in_gain(microphone, MICROPHONE_GAIN));
}
