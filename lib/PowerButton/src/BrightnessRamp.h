#pragma once

#include <stdint.h>

// Hold-to-dim brightness control, like a dimmer switch.
//
// While the button is held, brightness moves one level at a time so that a
// full sweep (0 to maxLevel) takes `fullSweepMs`. It stops at the ends. Each
// new hold goes the opposite way from the last one, except that a hold
// starting at an end always moves away from it (so at 0 it always goes up).
//
// Pure logic with no Arduino dependencies; see test/test_brightness_ramp.
class BrightnessRamp {
public:
    BrightnessRamp(uint8_t maxLevel, uint32_t fullSweepMs, uint8_t startLevel)
        : maxLevel_(maxLevel), fullSweepMs_(fullSweepMs), level_(startLevel) {}

    // Call often with whether the button is pressed and the current time.
    // Returns the brightness level to show (0 = off, maxLevel = full).
    uint8_t update(bool pressed, uint32_t nowMs) {
        if (!pressed) {
            holding_ = false;
            return level_;
        }
        if (!holding_) {
            holding_ = true;
            pressedAtMs_ = nowMs;
            stepsTaken_ = 0;
            if (level_ == 0) {
                goingUp_ = true;
            } else if (level_ == maxLevel_) {
                goingUp_ = false;
            } else {
                goingUp_ = !goingUp_;
            }
        }
        // How many steps should have happened by now. Computed from the total
        // time held (not per call) so the timing doesn't drift.
        uint32_t elapsed = nowMs - pressedAtMs_;
        uint32_t target = (uint32_t)((uint64_t)elapsed * maxLevel_ / fullSweepMs_);
        while (stepsTaken_ < target) {
            stepsTaken_++;
            if (goingUp_ && level_ < maxLevel_) {
                level_++;
            } else if (!goingUp_ && level_ > 0) {
                level_--;
            }
        }
        return level_;
    }

    uint8_t level() const { return level_; }

private:
    uint8_t maxLevel_;
    uint32_t fullSweepMs_;
    uint8_t level_;
    bool goingUp_ = false;  // so the first hold from the middle goes up
    bool holding_ = false;
    uint32_t pressedAtMs_ = 0;
    uint32_t stepsTaken_ = 0;
};
