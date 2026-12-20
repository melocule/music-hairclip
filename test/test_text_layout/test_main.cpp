#include <unity.h>

#include "TextLayout.h"

void setUp() {}
void tearDown() {}

// Pretend every character is 10 px wide (UTF-8 characters count once).
static int width10(const std::string &s) {
    int n = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) n++;
    return n * 10;
}

static void assertLines(const std::vector<std::string> &got, std::vector<std::string> want) {
    TEST_ASSERT_EQUAL_UINT32(want.size(), got.size());
    for (size_t i = 0; i < want.size(); i++) TEST_ASSERT_EQUAL_STRING(want[i].c_str(), got[i].c_str());
}

// Short text stays on one line.
void test_fits_on_one_line() {
    assertLines(wrapText("voices", 100, 2, width10), {"voices"});
}

// Wraps between words, never mid-word when it doesn't have to.
void test_wraps_at_spaces() {
    assertLines(wrapText("never gonna give you up", 100, 3, width10), {"never", "gonna give", "you up"});
}

// Too much text: the last allowed line ends in "..." and still fits.
void test_truncates_with_dots() {
    auto lines = wrapText("one two three four five six", 100, 2, width10);
    assertLines(lines, {"one two", "three..."});
    TEST_ASSERT_TRUE(width10(lines[1]) <= 100);
}

// A cut after a comma doesn't leave "bowie,...".
void test_no_comma_before_dots() {
    assertLines(wrapText("queen, david bowie, freddie mercury", 120, 2, width10), {"queen, david", "bowie..."});
}

// A single word longer than the line is broken rather than overflowing.
void test_breaks_long_word() {
    assertLines(wrapText("supercalifragilistic", 100, 3, width10), {"supercalif", "ragilistic"});
}

// Breaking never splits a multi-byte character (é is 2 bytes in UTF-8).
void test_keeps_utf8_characters_whole() {
    auto lines = wrapText("ééééééééééé", 100, 2, width10);
    TEST_ASSERT_EQUAL_STRING("éééééééééé", lines[0].c_str());
    TEST_ASSERT_EQUAL_STRING("é", lines[1].c_str());
}

void test_empty_text() {
    TEST_ASSERT_EQUAL_UINT32(0, wrapText("", 100, 2, width10).size());
}

// Spotify's page encodes some characters; they're decoded for display.
void test_decodes_html_entities() {
    TEST_ASSERT_EQUAL_STRING("Simon & Garfunkel", decodeHtmlEntities("Simon &amp; Garfunkel").c_str());
    TEST_ASSERT_EQUAL_STRING("Don't \"Stop\"", decodeHtmlEntities("Don&#39;t &quot;Stop&quot;").c_str());
    TEST_ASSERT_EQUAL_STRING("Beyoncé", decodeHtmlEntities("Beyonc&#xE9;").c_str());
    TEST_ASSERT_EQUAL_STRING("AT&T rocks", decodeHtmlEntities("AT&T rocks").c_str());  // bare & left alone
}

// Accented letters become plain ones the font can draw; fancy punctuation
// becomes ASCII; Korean (not in the font either) is left as it is.
void test_folds_accents() {
    TEST_ASSERT_EQUAL_STRING("Beyonce", foldAccents("Beyoncé").c_str());
    TEST_ASSERT_EQUAL_STRING("Sigur Ros - AEgir strasse", foldAccents("Sigur Rós – Ægir straße").c_str());
    TEST_ASSERT_EQUAL_STRING("Don't \"Stop\"...", foldAccents("Don’t “Stop”…").c_str());
    TEST_ASSERT_EQUAL_STRING("아이유", foldAccents("아이유").c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_fits_on_one_line);
    RUN_TEST(test_wraps_at_spaces);
    RUN_TEST(test_truncates_with_dots);
    RUN_TEST(test_no_comma_before_dots);
    RUN_TEST(test_breaks_long_word);
    RUN_TEST(test_keeps_utf8_characters_whole);
    RUN_TEST(test_empty_text);
    RUN_TEST(test_decodes_html_entities);
    RUN_TEST(test_folds_accents);
    return UNITY_END();
}
