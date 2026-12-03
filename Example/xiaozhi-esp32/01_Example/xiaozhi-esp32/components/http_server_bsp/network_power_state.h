#pragma once
#include <stdint.h>

class NetworkPowerState {
public:
    static constexpr uint64_t TimeoutMs = 5ULL * 60 * 1000;
    void Reset(uint64_t now) {
        disconnected_at_ = now;
        connected_ = busy_ = closing_ = false;
    }
    void Connected(bool connected, uint64_t now) {
        // A connected device never has an idle timeout. Start a fresh five
        // minutes only on the next actual transition to disconnected.
        if (connected || connected_) disconnected_at_ = now;
        connected_ = connected;
    }
    bool BeginTransfer() {
        if (closing_ || busy_) return false;
        busy_ = true; return true;
    }
    void EndTransfer() { busy_ = false; }
    int ClaimShutdown(uint64_t now) {
        if (connected_ || busy_ || closing_ || now - disconnected_at_ < TimeoutMs) return 0;
        closing_ = true; return 2;
    }
    bool ShutdownPending(uint64_t now) const {
        return closing_ && !connected_ && !busy_ && now - disconnected_at_ >= TimeoutMs;
    }
    void RetryShutdown() { closing_ = false; }
private:
    uint64_t disconnected_at_ = 0;
    bool connected_ = false, busy_ = false, closing_ = false;
};
