#include <unity.h>

#include "Lowercase.h"

void setUp() {}
void tearDown() {}

// Plain English text is lowercased; digits and punctuation are untouched.
void test_ascii() {
    TEST_ASSERT_EQUAL_STRING("run your shortcut 30s!", toLowerUtf8("Run your Shortcut 30s!").c_str());
}

// Accented capitals become their lowercase forms, so "BEYONCÉ" doesn't come
// out as "beyoncÉ".
void test_latin1_accents() {
    TEST_ASSERT_EQUAL_STRING("beyoncé ñ ü", toLowerUtf8("BEYONCÉ Ñ Ü").c_str());
}

// The multiplication sign shares the accented-capitals range but isn't a
// letter: it must not turn into "÷".
void test_multiplication_sign_kept() {
    TEST_ASSERT_EQUAL_STRING("170×170", toLowerUtf8("170×170").c_str());
}

// Other scripts (e.g. Korean) pass through unchanged, byte for byte.
void test_other_scripts_untouched() {
    TEST_ASSERT_EQUAL_STRING("아이유 iu", toLowerUtf8("아이유 IU").c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_ascii);
    RUN_TEST(test_latin1_accents);
    RUN_TEST(test_multiplication_sign_kept);
    RUN_TEST(test_other_scripts_untouched);
    return UNITY_END();
}
