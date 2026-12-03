#include "AudioButtons.h"

#include <Arduino.h>
#include <OneButton.h>

constexpr uint8_t AUDIO_BOOT_GPIO = 0;
constexpr uint8_t AUDIO_KEY_GPIO = 1;

static OneButton bootButton;
static OneButton keyButton;

void initAudioButtons(void (*onKeyClick)(), void (*onBootHold)(), void (*onBootRelease)()) {
  bootButton.setup(AUDIO_BOOT_GPIO, INPUT_PULLUP, true);
  bootButton.setDebounceMs(15);
  bootButton.setPressMs(1000);
  bootButton.attachLongPressStart(onBootHold);
  bootButton.attachLongPressStop(onBootRelease);

  keyButton.setup(AUDIO_KEY_GPIO, INPUT_PULLUP, true);
  keyButton.setDebounceMs(15);
  keyButton.attachClick(onKeyClick);
}

void pollAudioButtons() {
  bootButton.tick();
  keyButton.tick();
}

bool bootButtonHeld() {
  return digitalRead(AUDIO_BOOT_GPIO) == LOW;
}
