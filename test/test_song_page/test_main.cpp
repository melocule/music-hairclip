#include <unity.h>

#include "SongPage.h"

void setUp() {}
void tearDown() {}

static std::string find(const char *html) { return findArtists(html, strlen(html)); }

// The tag as it appears in a real page (copied from the page for "Voices").
void test_one_artist() {
    TEST_ASSERT_EQUAL_STRING("mamomo",
        find("<meta property=\"og:title\" content=\"Voices\"/><meta name=\"music:musician\" "
             "content=\"https://open.spotify.com/artist/3dzslGg34OtsTo6GZJFfBo\"/>"
             "<meta name=\"music:musician_description\" content=\"mamomo\"/>").c_str());
}

// One tag per artist: all of them, in page order.
void test_several_artists() {
    TEST_ASSERT_EQUAL_STRING("Queen, David Bowie",
        find("<meta name=\"music:musician_description\" content=\"Queen\"/>"
             "<meta name=\"music:musician_description\" content=\"David Bowie\"/>").c_str());
}

// Names stay HTML-encoded here; the screen code decodes them.
void test_keeps_encoding() {
    TEST_ASSERT_EQUAL_STRING("Simon &amp; Garfunkel",
        find("<meta name=\"music:musician_description\" content=\"Simon &amp; Garfunkel\"/>").c_str());
}

// A page without the tag (e.g. an error page) gives an empty artist.
void test_no_tag() {
    TEST_ASSERT_EQUAL_STRING("", find("<html><title>Page not found</title></html>").c_str());
}

// A page cut off mid-tag doesn't read past the end.
void test_cut_off_page() {
    const char page[] = "<meta name=\"music:musician_description\" content=\"mamo";
    TEST_ASSERT_EQUAL_STRING("", findArtists(page, sizeof(page) - 1).c_str());
}

// The page isn't NUL-terminated: only `len` bytes may be read. The text
// after the length here would match if the code ignored it.
void test_respects_length() {
    const char page[] = "<p>hi</p><meta name=\"music:musician_description\" content=\"hidden\"/>";
    TEST_ASSERT_EQUAL_STRING("", findArtists(page, 9).c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_one_artist);
    RUN_TEST(test_several_artists);
    RUN_TEST(test_keeps_encoding);
    RUN_TEST(test_no_tag);
    RUN_TEST(test_cut_off_page);
    RUN_TEST(test_respects_length);
    return UNITY_END();
}
