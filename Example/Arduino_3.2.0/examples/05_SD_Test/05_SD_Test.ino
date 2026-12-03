#include "Display.h"
#include "Storage.h"
#include "Buttons.h"

static bool ready;

void setup()
{
    Display::begin();
    ready = Storage::begin() && Buttons::begin();
    if (ready) Display::showNext();
}

void loop()
{
    if (ready && Buttons::waitForClick()) {
        Display::showNext();
    } else {
        delay(20);
    }
}
