#include <unity.h>

#include "HoldDetector.h"

static const uint32_t HOLD_MS = 2000;

void setUp() {}
void tearDown() {}

// A full-length hold fires once, at the threshold and not before.
void test_fires_when_held_long_enough() {
    HoldDetector d(HOLD_MS);
    TEST_ASSERT_FALSE(d.update(true, 0));
    TEST_ASSERT_FALSE(d.update(true, 1999));
    TEST_ASSERT_TRUE(d.update(true, 2000));
}

// A short tap must not turn the device on or off.
void test_short_press_does_not_fire() {
    HoldDetector d(HOLD_MS);
    d.update(true, 0);
    d.update(true, 1500);
    d.update(false, 1600);
    TEST_ASSERT_FALSE(d.update(false, 5000));
}

// Releasing restarts the timer: two 1.5 s presses don't add up to a hold.
void test_release_resets_timer() {
    HoldDetector d(HOLD_MS);
    d.update(true, 0);
    d.update(false, 1500);
    d.update(true, 1600);
    TEST_ASSERT_FALSE(d.update(true, 3100));  // only 1.5 s since re-press
    TEST_ASSERT_TRUE(d.update(true, 3600));   // 2 s since re-press
}

// Keeping the button down past the threshold fires only once, so one long
// press can't turn the device off and straight back on.
void test_fires_once_per_hold() {
    HoldDetector d(HOLD_MS);
    d.update(true, 0);
    TEST_ASSERT_TRUE(d.update(true, 2000));
    TEST_ASSERT_FALSE(d.update(true, 4000));
    TEST_ASSERT_FALSE(d.update(true, 9000));
    d.update(false, 9100);
    d.update(true, 9200);
    TEST_ASSERT_TRUE(d.update(true, 11200));  // a new hold works again
}

// After power-on the user is still holding the button; that same press must
// not immediately turn the device back off.
void test_wait_for_release_ignores_current_press() {
    HoldDetector d(HOLD_MS);
    d.waitForRelease();
    TEST_ASSERT_FALSE(d.update(true, 0));
    TEST_ASSERT_FALSE(d.update(true, 10000));
    d.update(false, 10100);
    d.update(true, 10200);
    TEST_ASSERT_TRUE(d.update(true, 12200));
}

// Waking from sleep: the hold started at boot (time 0), not when the code
// first checks the button.
void test_begin_hold_counts_from_given_time() {
    HoldDetector d(HOLD_MS);
    d.beginHold(0);
    TEST_ASSERT_TRUE(d.isHolding());
    TEST_ASSERT_TRUE(d.update(true, 2000));
}

// millis() wraps to 0 after ~49 days; a hold spanning the wrap still works.
void test_handles_millis_wraparound() {
    HoldDetector d(HOLD_MS);
    d.update(true, 0xFFFFFF00u);
    TEST_ASSERT_FALSE(d.update(true, 0x00000100u));  // ~512 ms later
    TEST_ASSERT_TRUE(d.update(true, 0x00000800u));   // ~2304 ms later
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_fires_when_held_long_enough);
    RUN_TEST(test_short_press_does_not_fire);
    RUN_TEST(test_release_resets_timer);
    RUN_TEST(test_fires_once_per_hold);
    RUN_TEST(test_wait_for_release_ignores_current_press);
    RUN_TEST(test_begin_hold_counts_from_given_time);
    RUN_TEST(test_handles_millis_wraparound);
    return UNITY_END();
}
