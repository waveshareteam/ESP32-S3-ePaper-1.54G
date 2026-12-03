#include <Arduino.h>
#include "AudioApp.h"
#include "AudioButtons.h"

static bool audioReady;

void setup() {
  Serial.begin(115200);
  audioReady = initAudioApp();
  if (!audioReady) return;

  initAudioButtons(toggleMusic, requestRecording, cancelRecordingRequest);
  Serial.println("KEY: play/stop Canon. Hold BOOT to record, release to replay.");
}

void loop() {
  if (!audioReady) {
    delay(100);
    return;
  }
  pollAudioButtons();
  updateAudioApp(bootButtonHeld());
}
