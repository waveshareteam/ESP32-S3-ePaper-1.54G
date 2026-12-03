#pragma once
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif
// Decode, stretch to the destination, dither to six colors, then pack two
// pixels per byte (left pixel in the high nibble). Does not write to SD.
esp_err_t album_image_load(const char *path, uint8_t *packed, size_t size,
                          unsigned width, unsigned height);
#ifdef __cplusplus
}
#endif
