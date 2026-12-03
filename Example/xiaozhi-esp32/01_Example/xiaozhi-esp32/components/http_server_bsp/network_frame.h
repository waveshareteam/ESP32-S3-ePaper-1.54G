#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
enum { NETWORK_WIDTH=400, NETWORK_HEIGHT=400,
       NETWORK_FRAME_BYTES=80000, NETWORK_PACKET_BYTES=80001 };
static inline bool network_pixel_valid(unsigned code) {
    return code <= 6 && code != 4;
}
static inline bool network_frame_valid(const uint8_t *frame, size_t size) {
    if (!frame || size != NETWORK_FRAME_BYTES) return false;
    for (size_t i=0; i<size; ++i)
        if (!network_pixel_valid(frame[i] >> 4) || !network_pixel_valid(frame[i] & 15)) return false;
    return true;
}
