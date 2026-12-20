#include <unity.h>

#include "SyncWindow.h"

static const uint32_t WINDOW_MS = 30000;

void setUp() {}
void tearDown() {}

// Wi-Fi must go off at 30 s: the window reports its timeout exactly once.
void test_times_out_once_after_30_seconds() {
    SyncWindow w(WINDOW_MS);
    w.open(1000);
    TEST_ASSERT_FALSE(w.timedOut(30999));
    TEST_ASSERT_TRUE(w.isOpen());
    TEST_ASSERT_TRUE(w.timedOut(31000));
    TEST_ASSERT_FALSE(w.isOpen());
    TEST_ASSERT_FALSE(w.timedOut(40000));  // not reported twice
}

// When a cover arrives the window closes early (saving battery), and a
// closed window never reports a timeout.
void test_close_early_suppresses_timeout() {
    SyncWindow w(WINDOW_MS);
    w.open(0);
    w.close();
    TEST_ASSERT_FALSE(w.isOpen());
    TEST_ASSERT_FALSE(w.timedOut(60000));
}

// Pressing the sync button again during a window restarts the 30 s.
void test_reopen_restarts_timer() {
    SyncWindow w(WINDOW_MS);
    w.open(0);
    w.open(20000);
    TEST_ASSERT_FALSE(w.timedOut(45000));
    TEST_ASSERT_TRUE(w.timedOut(50000));
}

// The on-screen countdown starts at 30 and rounds up, so it never shows 0
// while the window is still open.
void test_countdown() {
    SyncWindow w(WINDOW_MS);
    TEST_ASSERT_EQUAL_UINT32(0, w.secondsLeft(0));  // closed
    w.open(0);
    TEST_ASSERT_EQUAL_UINT32(30, w.secondsLeft(0));
    TEST_ASSERT_EQUAL_UINT32(30, w.secondsLeft(1));
    TEST_ASSERT_EQUAL_UINT32(1, w.secondsLeft(29999));
    TEST_ASSERT_EQUAL_UINT32(0, w.secondsLeft(30000));
}

// The board's clock wraps to 0 after ~49 days; a window across it still ends
// on time.
void test_handles_millis_wraparound() {
    SyncWindow w(WINDOW_MS);
    w.open(0xFFFFF000u);
    TEST_ASSERT_FALSE(w.timedOut(0xFFFFF000u + 29000));
    TEST_ASSERT_TRUE(w.timedOut(0xFFFFF000u + 30000));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_times_out_once_after_30_seconds);
    RUN_TEST(test_close_early_suppresses_timeout);
    RUN_TEST(test_reopen_restarts_timer);
    RUN_TEST(test_countdown);
    RUN_TEST(test_handles_millis_wraparound);
    return UNITY_END();
}
