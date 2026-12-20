// Runs ON THE BOARD (pio test -e music-hairclip), not on the computer.
//
// Checks that the JPEG decoder built into the ESP32-S3's ROM can read a cover
// made by Apple's image encoder (what iOS Shortcuts produces), and that the
// colours come out the same as a desktop decoder (Pillow) gives.

#include <Arduino.h>
#include <unity.h>

#include "../test_jpeg_info/apple_cover_jpg.h"
#include "rom/tjpgd.h"

struct Src {
    size_t pos;
    uint32_t pixels;
    uint64_t sum[3];
    uint8_t center[3];
};

static UINT in(JDEC *jd, BYTE *buf, UINT n)
{
    Src *s = (Src *)jd->device;
    size_t left = APPLE_COVER_JPG_LEN - s->pos;
    if (n > left) n = left;
    if (buf) memcpy(buf, APPLE_COVER_JPG + s->pos, n);
    s->pos += n;
    return n;
}

static UINT out(JDEC *jd, void *bitmap, JRECT *r)
{
    Src *s = (Src *)jd->device;
    const uint8_t *rgb = (const uint8_t *)bitmap;
    int w = r->right - r->left + 1;
    for (int y = r->top; y <= r->bottom; y++) {
        for (int x = r->left; x <= r->right; x++) {
            const uint8_t *p = rgb + ((y - r->top) * w + (x - r->left)) * 3;
            for (int c = 0; c < 3; c++) s->sum[c] += p[c];
            if (x == 85 && y == 85) memcpy(s->center, p, 3);
            s->pixels++;
        }
    }
    return 1;
}

void test_rom_decoder_reads_apple_jpeg()
{
    static uint8_t work[4096];
    Src s = {};
    JDEC jd;
    TEST_ASSERT_EQUAL_INT(JDR_OK, jd_prepare(&jd, in, work, sizeof(work), &s));
    TEST_ASSERT_EQUAL_UINT32(170, jd.width);
    TEST_ASSERT_EQUAL_UINT32(170, jd.height);
    TEST_ASSERT_EQUAL_INT(JDR_OK, jd_decomp(&jd, out, 0));

    // Every pixel was produced exactly once.
    TEST_ASSERT_EQUAL_UINT32(170 * 170, s.pixels);

    // Average colour matches Pillow's (204, 203, 203) within rounding.
    TEST_ASSERT_UINT8_WITHIN(4, 204, s.sum[0] / s.pixels);
    TEST_ASSERT_UINT8_WITHIN(4, 203, s.sum[1] / s.pixels);
    TEST_ASSERT_UINT8_WITHIN(4, 203, s.sum[2] / s.pixels);
    // So does one dark pixel in the middle: Pillow says (37, 37, 37).
    TEST_ASSERT_UINT8_WITHIN(12, 37, s.center[0]);
    TEST_ASSERT_UINT8_WITHIN(12, 37, s.center[1]);
    TEST_ASSERT_UINT8_WITHIN(12, 37, s.center[2]);
}

void setup()
{
    delay(2000);  // give the USB serial connection time to come up
    UNITY_BEGIN();
    RUN_TEST(test_rom_decoder_reads_apple_jpeg);
    UNITY_END();
}

void loop() {}
