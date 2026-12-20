#include <unity.h>

#include "JpegInfo.h"
#include "apple_cover_jpg.h"  // 170x170 JPEG made by Apple's encoder (sips)

void setUp() {}
void tearDown() {}

// The real case: a cover resized and converted by Apple's image encoder (the
// same one iOS Shortcuts uses) must be accepted, with the right size.
void test_accepts_apple_encoded_cover() {
    JpegInfo info = readJpegInfo(APPLE_COVER_JPG, APPLE_COVER_JPG_LEN);
    TEST_ASSERT_TRUE(info.check == JpegCheck::Ok);
    TEST_ASSERT_EQUAL_UINT16(170, info.width);
    TEST_ASSERT_EQUAL_UINT16(170, info.height);
}

// Minimal hand-built headers: signature, then a start-of-frame marker of the
// given type for a 300 wide x 200 high image.
static const uint8_t BASELINE[] = {
    0xFF, 0xD8,
    0xFF, 0xE0, 0x00, 0x04, 0x00, 0x00,              // a skipped APP0 segment
    0xFF, 0xC0, 0x00, 0x11, 0x08, 0x00, 0xC8, 0x01, 0x2C,
};
static const uint8_t PROGRESSIVE[] = {
    0xFF, 0xD8,
    0xFF, 0xC2, 0x00, 0x11, 0x08, 0x00, 0xC8, 0x01, 0x2C,
};
static const uint8_t ARITHMETIC[] = {
    0xFF, 0xD8,
    0xFF, 0xC9, 0x00, 0x11, 0x08, 0x00, 0xC8, 0x01, 0x2C,
};

// Width and height are read from the right bytes (height comes first).
void test_reads_size_after_skipping_segments() {
    JpegInfo info = readJpegInfo(BASELINE, sizeof(BASELINE));
    TEST_ASSERT_TRUE(info.check == JpegCheck::Ok);
    TEST_ASSERT_EQUAL_UINT16(300, info.width);
    TEST_ASSERT_EQUAL_UINT16(200, info.height);
}

// Progressive JPEGs are refused with a specific reason, so the Shortcut can
// show a useful error instead of the clip drawing garbage.
void test_rejects_progressive() {
    JpegInfo info = readJpegInfo(PROGRESSIVE, sizeof(PROGRESSIVE));
    TEST_ASSERT_TRUE(info.check == JpegCheck::Progressive);
}

void test_rejects_other_variants() {
    JpegInfo info = readJpegInfo(ARITHMETIC, sizeof(ARITHMETIC));
    TEST_ASSERT_TRUE(info.check == JpegCheck::Unsupported);
}

// A PNG (or anything else) sent by mistake is refused.
void test_rejects_png() {
    const uint8_t png[] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    TEST_ASSERT_TRUE(readJpegInfo(png, sizeof(png)).check == JpegCheck::NotJpeg);
}

// A cut-off upload must not read past the end of the data.
void test_truncated_upload_has_no_size() {
    TEST_ASSERT_TRUE(readJpegInfo(BASELINE, 12).check == JpegCheck::NoSize);
    TEST_ASSERT_TRUE(readJpegInfo(APPLE_COVER_JPG, 100).check == JpegCheck::NoSize);
}

void test_empty_upload_is_not_jpeg() {
    TEST_ASSERT_TRUE(readJpegInfo(BASELINE, 0).check == JpegCheck::NotJpeg);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_accepts_apple_encoded_cover);
    RUN_TEST(test_reads_size_after_skipping_segments);
    RUN_TEST(test_rejects_progressive);
    RUN_TEST(test_rejects_other_variants);
    RUN_TEST(test_rejects_png);
    RUN_TEST(test_truncated_upload_has_no_size);
    RUN_TEST(test_empty_upload_is_not_jpeg);
    return UNITY_END();
}
