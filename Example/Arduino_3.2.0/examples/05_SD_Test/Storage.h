#pragma once
#include <stdint.h>

namespace Storage {
bool begin();
bool readNext(uint8_t *image);
}
