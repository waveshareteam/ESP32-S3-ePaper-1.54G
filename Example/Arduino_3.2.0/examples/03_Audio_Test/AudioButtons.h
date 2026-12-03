#pragma once

void initAudioButtons(void (*onKeyClick)(), void (*onBootHold)(), void (*onBootRelease)());
void pollAudioButtons();
bool bootButtonHeld();
