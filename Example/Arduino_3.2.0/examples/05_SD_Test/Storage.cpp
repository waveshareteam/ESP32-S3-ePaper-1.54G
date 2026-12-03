#include "Storage.h"
#include "EPD_1in69e.h"

#include <SD_MMC.h>
#include <algorithm>
#include <vector>

namespace {
constexpr int SdClk = 3;
constexpr int SdCmd = 4;
constexpr int SdD0 = 2;
constexpr size_t RowBytes = (EPD_WIDTH * 3 + 3) & ~size_t(3);
constexpr size_t ImageStride = EPD_WIDTH / 2;
static_assert(ImageStride * EPD_HEIGHT == EPD_SIZE);

std::vector<String> paths;
size_t nextIndex;

void scanDirectory(const char *directory)
{
    File root = SD_MMC.open(directory);
    if (!root || !root.isDirectory()) return;

    for (File file = root.openNextFile(); file; file = root.openNextFile()) {
        String name = file.name();
        String extension = name.substring(name.length() > 4 ? name.length() - 4 : 0);
        extension.toLowerCase();
        if (!file.isDirectory() && !name.startsWith(".") && extension == ".bmp") {
            paths.emplace_back(file.path());
        }
        file.close();
    }
}

uint32_t le32(const uint8_t *p)
{
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) |
           (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

uint8_t panelColor(const uint8_t *bgr)
{
    switch ((uint32_t(bgr[2]) << 16) | (uint32_t(bgr[1]) << 8) | bgr[0]) {
        case 0x000000: return EPD_BLACK;
        case 0xffff00: return EPD_YELLOW;
        case 0xff0000: return EPD_RED;
        case 0x0000ff: return EPD_BLUE;
        case 0x00ff00: return EPD_GREEN;
        default: return EPD_WHITE;
    }
}

bool readBitmap(const char *path, uint8_t *image)
{
    File file = SD_MMC.open(path);
    uint8_t header[54];
    if (!file || file.read(header, sizeof(header)) != sizeof(header)) return false;
    const uint32_t offset = le32(header + 10);
    const uint32_t dibSize = le32(header + 14);
    const uint32_t height = le32(header + 22);
    const bool topDown = height == uint32_t(-EPD_HEIGHT);
    if (header[0] != 'B' || header[1] != 'M' || dibSize < 40 ||
        le32(header + 18) != EPD_WIDTH || (height != EPD_HEIGHT && !topDown) ||
        header[26] != 1 || header[27] != 0 || header[28] != 24 || header[29] != 0 ||
        le32(header + 30) != 0 || offset < sizeof(header) ||
        dibSize > offset - 14 ||
        uint64_t(offset) + RowBytes * EPD_HEIGHT > file.size() || !file.seek(offset)) {
        return false;
    }

    uint8_t row[RowBytes];
    for (size_t y = 0; y < EPD_HEIGHT; ++y) {
        if (file.read(row, sizeof(row)) != sizeof(row)) return false;
        auto *out = image + (topDown ? y : EPD_HEIGHT - 1 - y) * ImageStride;
        for (size_t x = 0; x < ImageStride; ++x) {
            const uint8_t *pair = row + x * 6;
            out[x] = (panelColor(pair) << 4) | panelColor(pair + 3);
        }
    }
    return true;
}
}

bool Storage::begin()
{
    if (!SD_MMC.setPins(SdClk, SdCmd, SdD0) ||
        !SD_MMC.begin("/sdcard", true, false, SDMMC_FREQ_HIGHSPEED)) {
        Serial.println("SDMMC mount failed");
        return false;
    }
    scanDirectory("/img");
    std::sort(paths.begin(), paths.end(), [](const String &a, const String &b) {
        return a.compareTo(b) < 0;
    });
    Serial.printf("BMP files found in /img: %u\n", unsigned(paths.size()));
    return !paths.empty();
}

bool Storage::readNext(uint8_t *image)
{
    for (size_t tried = 0; tried < paths.size(); ++tried) {
        const String &path = paths[nextIndex];
        nextIndex = (nextIndex + 1) % paths.size();
        if (readBitmap(path.c_str(), image)) {
            Serial.printf("Displaying %s\n", path.c_str());
            return true;
        }
        Serial.printf("Skipping invalid BMP: %s\n", path.c_str());
    }
    return false;
}
