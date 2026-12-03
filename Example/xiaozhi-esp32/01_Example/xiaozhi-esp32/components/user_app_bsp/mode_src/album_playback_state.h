#pragma once
#include <stdint.h>

// Protected by the Xiaozhi album mutex. Time is monotonic milliseconds.
class AlbumPlaybackState {
public:
    bool Start(int count, uint32_t now) {
        if (count <= 0) return false;
        enabled_ = true; last_ = now; return true;
    }
    void Stop() { enabled_ = false; }
    bool SetInterval(uint32_t seconds, int count, uint32_t now) {
        if (!seconds || seconds > 240U * 3600U || count <= 0) return false;
        interval_ = seconds * 1000U;
        return Start(count, now);
    }
    bool Select(int index, int count) {
        if (busy_ || index < 0 || index >= count) return false;
        Stop(); manual_ = index; next_ = (index + 1) % count; return true;
    }
    int TakeNext(int count, uint32_t now) {
        if (busy_ || count <= 0) return -1;
        int index = manual_;
        if (index >= 0) manual_ = -1;
        else if (enabled_ && now - last_ >= interval_) {
            index = next_ % count; next_ = (index + 1) % count;
        }
        if (index >= 0) busy_ = true;
        return index;
    }
    void Complete(uint32_t now) { busy_ = false; last_ = now; }
    bool Enabled() const { return enabled_; }
    uint32_t Interval() const { return interval_; }
private:
    bool enabled_ = false, busy_ = false;
    uint32_t interval_ = 5U * 60U * 1000U, last_ = 0;
    int next_ = 0, manual_ = -1;
};
