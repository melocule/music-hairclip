#include <unity.h>

#include "BrightnessRamp.h"

static const uint8_t MAX = 16;          // the backlight chip's 16 levels
static const uint32_t SWEEP_MS = 3000;  // 0% to 100% in 3 seconds

void setUp() {}
void tearDown() {}

// The requirement: holding from 0% reaches 100% in 3 seconds, and not
// noticeably sooner (it's just short of full at 2.9 s).
void test_zero_to_full_in_three_seconds() {
    BrightnessRamp r(MAX, SWEEP_MS, 0);
    r.update(true, 0);
    TEST_ASSERT_EQUAL_UINT8(15, r.update(true, 2900));
    TEST_ASSERT_EQUAL_UINT8(16, r.update(true, 3000));
}

// The steps are spread evenly: halfway through the hold, halfway bright.
void test_ramps_evenly() {
    BrightnessRamp r(MAX, SWEEP_MS, 0);
    r.update(true, 0);
    TEST_ASSERT_EQUAL_UINT8(8, r.update(true, 1500));
}

// Releasing keeps the brightness where it was.
void test_release_keeps_level() {
    BrightnessRamp r(MAX, SWEEP_MS, 0);
    r.update(true, 0);
    r.update(true, 1500);
    TEST_ASSERT_EQUAL_UINT8(8, r.update(false, 1600));
    TEST_ASSERT_EQUAL_UINT8(8, r.update(false, 9000));
}

// Holding past the end stays at the end instead of wrapping or bouncing,
// so you can't overshoot 100% by holding a little too long.
void test_stops_at_full() {
    BrightnessRamp r(MAX, SWEEP_MS, 0);
    r.update(true, 0);
    TEST_ASSERT_EQUAL_UINT8(16, r.update(true, 10000));
}

// From full brightness, a hold dims all the way to 0% in 3 seconds.
void test_from_full_goes_down() {
    BrightnessRamp r(MAX, SWEEP_MS, 16);
    r.update(true, 0);
    TEST_ASSERT_EQUAL_UINT8(0, r.update(true, 3000));
    TEST_ASSERT_EQUAL_UINT8(0, r.update(true, 8000));
}

// Like a dimmer: each new hold reverses direction, so you can fine-tune
// up and down without having to hit an end first.
void test_each_hold_reverses_direction() {
    BrightnessRamp r(MAX, SWEEP_MS, 8);
    r.update(true, 0);
    TEST_ASSERT_EQUAL_UINT8(10, r.update(true, 400));  // first hold: up
    r.update(false, 500);
    r.update(true, 1000);
    TEST_ASSERT_EQUAL_UINT8(8, r.update(true, 1400));  // second hold: down
    r.update(false, 1500);
    r.update(true, 2000);
    TEST_ASSERT_EQUAL_UINT8(10, r.update(true, 2400)); // third hold: up again
}

// A quick tap (under one step, ~190 ms) doesn't change anything.
void test_tap_does_nothing() {
    BrightnessRamp r(MAX, SWEEP_MS, 8);
    r.update(true, 0);
    TEST_ASSERT_EQUAL_UINT8(8, r.update(true, 150));
    TEST_ASSERT_EQUAL_UINT8(8, r.update(false, 160));
}

// The board's clock (millis) wraps to 0 after ~49 days; a hold across the
// wrap still ramps normally.
void test_handles_millis_wraparound() {
    BrightnessRamp r(MAX, SWEEP_MS, 0);
    r.update(true, 0xFFFFFF00u);
    TEST_ASSERT_EQUAL_UINT8(8, r.update(true, 0xFFFFFF00u + 1500));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_zero_to_full_in_three_seconds);
    RUN_TEST(test_ramps_evenly);
    RUN_TEST(test_release_keeps_level);
    RUN_TEST(test_stops_at_full);
    RUN_TEST(test_from_full_goes_down);
    RUN_TEST(test_each_hold_reverses_direction);
    RUN_TEST(test_tap_does_nothing);
    RUN_TEST(test_handles_millis_wraparound);
    return UNITY_END();
}
