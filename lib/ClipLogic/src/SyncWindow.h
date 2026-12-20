#pragma once

#include <stdint.h>

// The time-limited window during which the clip has Wi-Fi on and accepts an
// album cover. It closes after `lengthMs`, or as soon as a cover arrives, so
// Wi-Fi (the biggest battery drain) is on for as little time as possible.
//
// Pure logic with no Arduino dependencies; see test/test_sync_window.
class SyncWindow {
public:
    explicit SyncWindow(uint32_t lengthMs) : lengthMs_(lengthMs) {}

    // Open the window (or restart its timer if it's already open).
    void open(uint32_t nowMs) {
        open_ = true;
        openedAtMs_ = nowMs;
    }

    void close() { open_ = false; }

    // Call often. Returns true once, at the moment the window times out, so
    // the caller knows to switch Wi-Fi off.
    bool timedOut(uint32_t nowMs) {
        if (open_ && nowMs - openedAtMs_ >= lengthMs_) {  // wraps safely
            open_ = false;
            return true;
        }
        return false;
    }

    bool isOpen() const { return open_; }

    // Whole seconds left, rounded up, for a countdown on screen.
    uint32_t secondsLeft(uint32_t nowMs) const {
        if (!open_) {
            return 0;
        }
        uint32_t elapsed = nowMs - openedAtMs_;
        if (elapsed >= lengthMs_) {
            return 0;
        }
        return (lengthMs_ - elapsed + 999) / 1000;
    }

private:
    uint32_t lengthMs_;
    uint32_t openedAtMs_ = 0;
    bool open_ = false;
};
