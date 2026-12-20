#pragma once

#include <stdint.h>

// Detects a "long press": a button held down continuously for at least
// `holdMs` milliseconds. Pure logic with no Arduino dependencies, so it can
// be unit-tested on a computer (see test/test_hold_detector).
//
// Call update() often (e.g. every loop) with whether the button is pressed
// and the current time. It returns true exactly once per hold, at the moment
// the hold reaches `holdMs`. The button must be released before another hold
// can be detected, so one long press never triggers twice.
class HoldDetector {
public:
    explicit HoldDetector(uint32_t holdMs) : holdMs_(holdMs) {}

    // Treat the button as already held and already "used up": nothing fires
    // until it has been released. Used right after power-on, when the user is
    // still holding the button that turned the device on.
    void waitForRelease() { state_ = State::WaitingForRelease; }

    bool update(bool pressed, uint32_t nowMs) {
        switch (state_) {
        case State::Idle:
            if (pressed) {
                state_ = State::Holding;
                pressedAtMs_ = nowMs;
            }
            break;
        case State::Holding:
            if (!pressed) {
                state_ = State::Idle;
            } else if (nowMs - pressedAtMs_ >= holdMs_) {  // wraps safely
                state_ = State::WaitingForRelease;
                return true;
            }
            break;
        case State::WaitingForRelease:
            if (!pressed) {
                state_ = State::Idle;
            }
            break;
        }
        return false;
    }

    // Start a hold that began at `pressedAtMs` (e.g. time 0 when the chip
    // woke up because the button was pressed).
    void beginHold(uint32_t pressedAtMs) {
        state_ = State::Holding;
        pressedAtMs_ = pressedAtMs;
    }

    bool isHolding() const { return state_ == State::Holding; }

private:
    enum class State { Idle, Holding, WaitingForRelease };

    uint32_t holdMs_;
    uint32_t pressedAtMs_ = 0;
    State state_ = State::Idle;
};
