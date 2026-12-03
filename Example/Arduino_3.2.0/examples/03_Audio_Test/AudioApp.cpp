#include "AudioApp.h"

#include <Arduino.h>
#include <algorithm>
#include <cstring>
#include "esp_heap_caps.h"
#include "AudioBoard.h"
#include "canon_pcm.h"

constexpr size_t RECORD_CAPACITY = AUDIO_SAMPLE_RATE * AUDIO_CHANNELS * (AUDIO_BITS_PER_SAMPLE / 8) * 10;
constexpr size_t CHUNK_SIZE = 256;
constexpr int MUSIC_VOLUME = 90;
constexpr int RECORDING_VOLUME = 100;

enum class AudioState { Idle, Music, Recording, Replay };

static esp_codec_dev_handle_t speaker;
static esp_codec_dev_handle_t microphone;
static uint8_t *recording;
static size_t recordedBytes;
static size_t playbackOffset;
static bool recordRequested;
static AudioState state = AudioState::Idle;

bool initAudioApp() {
  recording = static_cast<uint8_t *>(heap_caps_malloc(RECORD_CAPACITY, MALLOC_CAP_SPIRAM));
  if (recording == nullptr) {
    Serial.println("Recording needs 640000 bytes of PSRAM. Enable PSRAM in Arduino Tools.");
    return false;
  }
  if (initAudioBoard(speaker, microphone)) return true;
  heap_caps_free(recording);
  return false;
}

void toggleMusic() {
  if (state == AudioState::Music) {
    state = AudioState::Idle;
    Serial.println("Music stopped");
  } else if (state == AudioState::Idle &&
             checkAudioResult("Music volume", esp_codec_dev_set_out_vol(speaker, MUSIC_VOLUME))) {
    playbackOffset = 0;
    state = AudioState::Music;
    Serial.println("Playing Canon");
  }
}

void requestRecording() {
  recordRequested = true;
}

void cancelRecordingRequest() {
  recordRequested = false;
}

static void recordChunk(bool bootHeld) {
  if (bootHeld && recordedBytes < RECORD_CAPACITY &&
      checkAudioResult("Microphone read",
                       esp_codec_dev_read(microphone, recording + recordedBytes, CHUNK_SIZE))) {
    recordedBytes += CHUNK_SIZE;
    return;
  }

  Serial.printf("Recording finished (%u bytes)\n", unsigned(recordedBytes));
  state = AudioState::Idle;
  if (recordedBytes > 0 &&
      checkAudioResult("Replay volume", esp_codec_dev_set_out_vol(speaker, RECORDING_VOLUME))) {
    playbackOffset = 0;
    state = AudioState::Replay;
    Serial.println("Playing recording");
  }
}

static void playChunk() {
  const bool music = state == AudioState::Music;
  const uint8_t *data = music ? canonPcm : recording;
  const size_t total = music ? sizeof(canonPcm) : recordedBytes;
  const size_t length = std::min(CHUNK_SIZE, total - playbackOffset);

  // esp_codec_dev_write may apply software volume in place.
  alignas(4) uint8_t chunk[CHUNK_SIZE];
  memcpy(chunk, data + playbackOffset, length);
  if (!checkAudioResult("Speaker write", esp_codec_dev_write(speaker, chunk, length))) {
    state = AudioState::Idle;
    return;
  }
  playbackOffset += length;
  if (playbackOffset == total) {
    state = AudioState::Idle;
    Serial.println(music ? "Music finished" : "Recording playback finished");
  }
}

void updateAudioApp(bool bootHeld) {
  if (state == AudioState::Idle && recordRequested && bootHeld) {
    recordRequested = false;
    recordedBytes = 0;
    state = AudioState::Recording;
    Serial.println("Recording");
  }

  switch (state) {
    case AudioState::Recording:
      recordChunk(bootHeld);
      break;
    case AudioState::Music:
    case AudioState::Replay:
      playChunk();
      break;
    case AudioState::Idle:
      delay(5);
      break;
  }
}
