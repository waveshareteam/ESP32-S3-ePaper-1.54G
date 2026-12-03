#pragma once
#include <stdint.h>

// Timing, debounce and click classification belong to espressif/button.
class ModeSelectionState {
public:
    enum class Action { None, Next, Confirm };
    Action Click(uint8_t count) {
        if (!count) return Action::None;
        for (unsigned i=0; i<count; ++i) selected_ = selected_ % 3 + 1;
        return Action::Next;
    }
    Action LongPress() const { return selected_ ? Action::Confirm : Action::None; }
    uint8_t Selected() const { return selected_; }
private:
    uint8_t selected_ = 0;
};
