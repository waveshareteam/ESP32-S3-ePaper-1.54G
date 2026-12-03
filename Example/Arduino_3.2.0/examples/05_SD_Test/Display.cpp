#include "Display.h"
#include "Storage.h"
#include "EPD_1in69e.h"
#include "esp_heap_caps.h"

void Display::begin()
{
    DEV_Module_Init();
}

void Display::showNext()
{
    auto *image = static_cast<uint8_t *>(heap_caps_malloc(EPD_SIZE, MALLOC_CAP_SPIRAM));
    if (!image) image = static_cast<uint8_t *>(malloc(EPD_SIZE));
    if (!image) {
        Serial.println("Unable to allocate e-paper image buffer");
        return;
    }

    if (Storage::readNext(image) && EPD_1IN69E_Init(0xFF)) {
        EPD_1IN69E_Display(image);
        DEV_Delay_ms(3000);
        EPD_1IN69E_Sleep();
        DEV_Delay_ms(2000);
    }
    free(image);
}
