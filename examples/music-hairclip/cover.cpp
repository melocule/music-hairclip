#include "cover.h"

#include <LittleFS.h>

#include "JpegInfo.h"
#include "fonts.h"
#include "rom/tjpgd.h"  // JPEG decoder built into the ESP32-S3's ROM

static const char *COVER_PATH = "/cover.jpg";
static bool fsReady = false;

// ---- Decoding --------------------------------------------------------------
// The ROM decoder pulls bytes through jpegIn() and hands back the picture in
// small blocks (up to 16x16 pixels) through jpegOut(), so the whole image
// never has to be in memory at once.

struct JpegSource {
    const uint8_t *data;
    size_t len;
    size_t pos;
    int16_t x0, y0;  // where the image's top-left corner goes on screen
    TFT_eSPI *tft;
};

static UINT jpegIn(JDEC *jd, BYTE *buf, UINT n)
{
    JpegSource *src = (JpegSource *)jd->device;
    size_t left = src->len - src->pos;
    if (n > left) {
        n = left;
    }
    if (buf) {
        memcpy(buf, src->data + src->pos, n);
    }
    src->pos += n;
    return n;
}

static UINT jpegOut(JDEC *jd, void *bitmap, JRECT *rect)
{
    JpegSource *src = (JpegSource *)jd->device;
    static uint16_t block[16 * 16];
    const uint8_t *rgb = (const uint8_t *)bitmap;  // 3 bytes per pixel
    int w = rect->right - rect->left + 1;
    int h = rect->bottom - rect->top + 1;
    for (int i = 0; i < w * h; i++) {
        // 24-bit colour to the screen's 16-bit "RGB565" format.
        uint8_t r = rgb[i * 3], g = rgb[i * 3 + 1], b = rgb[i * 3 + 2];
        block[i] = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
    }
    src->tft->pushImage(src->x0 + rect->left, src->y0 + rect->top, w, h, block);
    return 1;
}

static bool drawJpeg(TFT_eSPI &tft, const uint8_t *data, size_t len, uint16_t width, uint16_t height)
{
    static uint8_t work[4096];  // the decoder's scratch memory
    JpegSource src = {data, len, 0, 0, 0, &tft};
    src.x0 = (tft.width() - width) / 2;
    src.y0 = (tft.height() - height) / 2;
    JDEC jd;
    if (jd_prepare(&jd, jpegIn, work, sizeof(work), &src) != JDR_OK) {
        return false;
    }
    tft.fillScreen(TFT_BLACK);
    tft.setSwapBytes(true);
    return jd_decomp(&jd, jpegOut, 0) == JDR_OK;
}

// ---- Public functions ------------------------------------------------------

void coverBegin()
{
    // `true`: if the storage area has never been used, format it first.
    fsReady = LittleFS.begin(true);
}

static void drawPlaceholder(TFT_eSPI &tft)
{
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextDatum(MC_DATUM);
    useTitleFont(tft);
    tft.drawString("music-hairclip", tft.width() / 2, tft.height() / 2);
}

void coverDrawSaved(TFT_eSPI &tft)
{
    if (!fsReady || !LittleFS.exists(COVER_PATH)) {
        drawPlaceholder(tft);
        return;
    }
    fs::File f = LittleFS.open(COVER_PATH, "r");
    size_t len = f.size();
    uint8_t *buf = len <= COVER_MAX_BYTES ? (uint8_t *)ps_malloc(len) : nullptr;
    bool ok = buf && f.read(buf, len) == len;
    f.close();
    if (ok) {
        JpegInfo info = readJpegInfo(buf, len);
        ok = info.check == JpegCheck::Ok && drawJpeg(tft, buf, len, info.width, info.height);
    }
    free(buf);
    if (!ok) {
        drawPlaceholder(tft);
    }
}

const char *coverShowAndSave(TFT_eSPI &tft, const uint8_t *jpeg, size_t len)
{
    JpegInfo info = readJpegInfo(jpeg, len);
    switch (info.check) {
    case JpegCheck::Ok:
        break;
    case JpegCheck::NotJpeg:
        return "Not a JPEG. Use Convert Image to JPEG.";
    case JpegCheck::Progressive:
        return "Progressive JPEG isn't supported.";
    case JpegCheck::Unsupported:
        return "This kind of JPEG isn't supported.";
    case JpegCheck::NoSize:
        return "The image was cut off. Try again.";
    }
    if (info.width > COVER_SIZE || info.height > COVER_SIZE) {
        return "Too big. Resize the image to 170x170.";
    }
    if (!drawJpeg(tft, jpeg, len, info.width, info.height)) {
        return "Couldn't decode the image.";
    }
    if (fsReady) {
        // Write to a temporary file, then swap it in, so a power cut mid-write
        // can't leave a half-written cover behind.
        fs::File f = LittleFS.open("/cover.tmp", "w");
        bool ok = f && f.write(jpeg, len) == len;
        f.close();
        if (ok) {
            LittleFS.remove(COVER_PATH);
            LittleFS.rename("/cover.tmp", COVER_PATH);
        }
    }
    return nullptr;
}
