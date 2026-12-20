#include <unity.h>

#include "CoverColor.h"

void setUp() {}
void tearDown() {}

static void fill(CoverColor &c, Rgb px, int n) {
    for (int i = 0; i < n; i++) c.add(px.r, px.g, px.b);
}

// A mostly grey/white cover with a red patch: the vivid red wins, the way
// Spotify picks the colour that stands out rather than a muddy average.
void test_vivid_colour_wins_over_grey() {
    CoverColor c;
    fill(c, {200, 200, 200}, 800);
    fill(c, {220, 30, 40}, 200);
    Rgb m = c.mainColor();
    TEST_ASSERT_TRUE(m.r > 150 && m.g < 80 && m.b < 80);
}

// A black-and-white cover gives a grey, not a random tint.
void test_grey_cover_gives_grey() {
    CoverColor c;
    fill(c, {30, 30, 30}, 500);
    fill(c, {180, 180, 180}, 500);
    Rgb m = c.mainColor();
    TEST_ASSERT_EQUAL_UINT8(m.r, m.g);
    TEST_ASSERT_EQUAL_UINT8(m.g, m.b);
}

// Dark noisy pixels (shadows) don't decide the colour.
void test_dark_pixels_ignored() {
    CoverColor c;
    fill(c, {30, 0, 0}, 900);     // very dark red: ignored
    fill(c, {40, 60, 200}, 100);  // blue
    Rgb m = c.mainColor();
    TEST_ASSERT_TRUE(m.b > m.r && m.b > m.g);
}

// The top of the gradient is capped at a medium brightness even for a very
// bright cover, so white text on it stays readable; the hue is kept.
void test_top_is_darkened_but_same_hue() {
    CoverColor c;
    fill(c, {255, 230, 40}, 100);  // bright yellow
    Rgb t = c.top();
    TEST_ASSERT_EQUAL_UINT8(150, t.r);
    TEST_ASSERT_TRUE(t.g > 120 && t.b < 40);
}

// The bottom is the same hue, nearly black.
void test_bottom_is_nearly_black() {
    CoverColor c;
    fill(c, {40, 60, 200}, 100);
    Rgb b = c.bottom();
    TEST_ASSERT_EQUAL_UINT8(30, b.b);
    TEST_ASSERT_TRUE(b.r < b.b && b.g < b.b);
}

// Blending: exact ends, and halfway is halfway.
void test_blend() {
    Rgb a = {200, 100, 0}, b = {0, 0, 100};
    Rgb top = CoverColor::blend(a, b, 0, 101);
    Rgb mid = CoverColor::blend(a, b, 50, 101);
    Rgb bot = CoverColor::blend(a, b, 100, 101);
    TEST_ASSERT_EQUAL_UINT8(200, top.r);
    TEST_ASSERT_EQUAL_UINT8(100, mid.r);
    TEST_ASSERT_EQUAL_UINT8(50, mid.b);
    TEST_ASSERT_EQUAL_UINT8(100, bot.b);
    TEST_ASSERT_EQUAL_UINT8(0, bot.r);
}

// The screen's 16-bit colour format: pure white and pure red.
void test_to565() {
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, CoverColor::to565({255, 255, 255}));
    TEST_ASSERT_EQUAL_HEX16(0xF800, CoverColor::to565({255, 0, 0}));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_vivid_colour_wins_over_grey);
    RUN_TEST(test_grey_cover_gives_grey);
    RUN_TEST(test_dark_pixels_ignored);
    RUN_TEST(test_top_is_darkened_but_same_hue);
    RUN_TEST(test_bottom_is_nearly_black);
    RUN_TEST(test_blend);
    RUN_TEST(test_to565);
    return UNITY_END();
}
