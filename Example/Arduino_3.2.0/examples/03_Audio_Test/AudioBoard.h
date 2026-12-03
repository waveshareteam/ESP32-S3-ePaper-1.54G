#pragma once

#include "src/esp_codec_dev/include/esp_codec_dev.h"

constexpr uint32_t AUDIO_SAMPLE_RATE = 16000;
constexpr uint8_t AUDIO_CHANNELS = 2;
constexpr uint8_t AUDIO_BITS_PER_SAMPLE = 16;

bool initAudioBoard(esp_codec_dev_handle_t &speaker, esp_codec_dev_handle_t &microphone);
bool checkAudioResult(const char *operation, int result);
