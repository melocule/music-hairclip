#include "cover.h"

#include <LittleFS.h>

#include "CoverColor.h"
#include "JpegInfo.h"
#include "Lowercase.h"
#include "TextLayout.h"
#include "fonts.h"
#include "rom/tjpgd.h"  // JPEG decoder built into the ESP32-S3's ROM

static const char *COVER_PATH = "/cover.jpg";
static const char *SONG_PATH = "/song.txt";  // title, newline, artist
static const size_t SONG_FIELD_MAX = 200;     // bytes, per field
static bool fsReady = false;

// ---- Decoding --------------------------------------------------------------
// The ROM decoder pulls bytes through jpegIn() and hands back the picture in
// small blocks (up to 16x16 pixels) through jpegOut(). The blocks are
// collected into `pixels`, so the background (whose colour comes from the
// whole picture) can be drawn before the cover goes on top of it.

struct JpegSource {
    const uint8_t *data;
    size_t len;
    size_t pos;
    uint16_t *pixels;  // width x height, in the screen's 16-bit format
    uint16_t width;
    CoverColor *color;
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
    const uint8_t *rgb = (const uint8_t *)bitmap;  // 3 bytes per pixel
    for (int y = rect->top; y <= rect->bottom; y++) {
        for (int x = rect->left; x <= rect->right; x++, rgb += 3) {
            src->color->add(rgb[0], rgb[1], rgb[2]);
            // 24-bit colour to the screen's 16-bit "RGB565" format.
            src->pixels[y * src->width + x] = CoverColor::to565({rgb[0], rgb[1], rgb[2]});
        }
    }
    return 1;
}

// Decodes the JPEG into a new buffer (free it with free()), noting the
// cover's colours in `color`. Returns nullptr if it can't be decoded.
static uint16_t *decodeJpeg(const uint8_t *data, size_t len, uint16_t width, uint16_t height, CoverColor &color)
{
    static uint8_t work[4096];  // the decoder's scratch memory
    uint16_t *pixels = (uint16_t *)ps_malloc((size_t)width * height * 2);
    if (!pixels) {
        return nullptr;
    }
    JpegSource src = {data, len, 0, pixels, width, &color};
    JDEC jd;
    if (jd_prepare(&jd, jpegIn, work, sizeof(work), &src) != JDR_OK || jd_decomp(&jd, jpegOut, 0) != JDR_OK) {
        free(pixels);
        return nullptr;
    }
    return pixels;
}

// ---- Drawing ---------------------------------------------------------------

// What's drawn on screen: lowercase, HTML codes decoded, accents dropped.
static std::string forScreen(const String &text)
{
    return toLowerUtf8(foldAccents(decodeHtmlEntities(text.c_str())));
}

// The song title (up to 3 lines) and artist (up to 2), left-aligned in the
// space right of the cover and centred top to bottom.
static void drawSongText(TFT_eSPI &tft, const String &title, const String &artist, Rgb top, Rgb bottom)
{
    const int x = COVER_SIZE + 12;
    const int maxWidth = tft.width() - x - 8;
    const int gap = 6;  // between the title and the artist
    auto widthOf = [&tft](const std::string &s) { return (int)tft.textWidth(s.c_str()); };

    useSongFont(tft);
    std::vector<std::string> titleLines = wrapText(forScreen(title), maxWidth, 3, widthOf);
    int titleHeight = tft.fontHeight();
    useBodyFont(tft);
    std::vector<std::string> artistLines = wrapText(forScreen(artist), maxWidth, 2, widthOf);
    int artistHeight = tft.fontHeight();

    int total = titleLines.size() * titleHeight + artistLines.size() * artistHeight;
    if (!titleLines.empty() && !artistLines.empty()) {
        total += gap;
    }
    int y = (tft.height() - total) / 2;

    tft.setTextDatum(TL_DATUM);
    const Rgb white = {255, 255, 255};
    // Each line is drawn over the gradient's colour at its middle, which the
    // font's soft edges blend into.
    useSongFont(tft);
    for (const std::string &line : titleLines) {
        Rgb bg = CoverColor::blend(top, bottom, y + titleHeight / 2, tft.height());
        tft.setTextColor(CoverColor::to565(white), CoverColor::to565(bg));
        drawText(tft, line.c_str(), x, y);
        y += titleHeight;
    }
    if (!titleLines.empty()) {
        y += gap;
    }
    useBodyFont(tft);
    for (const std::string &line : artistLines) {
        Rgb bg = CoverColor::blend(top, bottom, y + artistHeight / 2, tft.height());
        Rgb dim = CoverColor::blend(white, bg, 3, 10);  // 70% white, 30% background
        tft.setTextColor(CoverColor::to565(dim), CoverColor::to565(bg));
        drawText(tft, line.c_str(), x, y);
        y += artistHeight;
    }
}

// Draws the whole now-playing screen. Returns false if the JPEG can't be
// decoded, leaving the screen as it was.
static bool drawNowPlaying(TFT_eSPI &tft, const uint8_t *jpeg, size_t len, uint16_t width, uint16_t height,
                           const String &title, const String &artist)
{
    CoverColor color;
    uint16_t *pixels = decodeJpeg(jpeg, len, width, height, color);
    if (!pixels) {
        return false;
    }
    Rgb top = color.top(), bottom = color.bottom();
    tft.startWrite();
    for (int y = 0; y < tft.height(); y++) {
        tft.drawFastHLine(0, y, tft.width(), CoverColor::to565(CoverColor::blend(top, bottom, y, tft.height())));
    }
    tft.endWrite();

    bool hasText = title.length() > 0 || artist.length() > 0;
    int coverX = hasText ? (COVER_SIZE - width) / 2 : (tft.width() - width) / 2;
    tft.setSwapBytes(true);
    tft.pushImage(coverX, (tft.height() - height) / 2, width, height, pixels);
    free(pixels);

    if (hasText) {
        drawSongText(tft, title, artist, top, bottom);
    }
    return true;
}

// Keeps a field to one line of at most SONG_FIELD_MAX bytes, without
// cutting a multi-byte character in half.
static String cleanField(const String &in)
{
    String s = in;
    s.replace("\r", " ");
    s.replace("\n", " ");
    s.trim();
    if (s.length() > SONG_FIELD_MAX) {
        size_t cut = SONG_FIELD_MAX;
        while (cut > 0 && ((uint8_t)s[cut] & 0xC0) == 0x80) {
            cut--;
        }
        s = s.substring(0, cut);
    }
    return s;
}

static bool writeFile(const char *path, const uint8_t *data, size_t len)
{
    // Write to a temporary file, then swap it in, so a power cut mid-write
    // can't leave a half-written file behind.
    fs::File f = LittleFS.open("/save.tmp", "w");
    bool ok = f && f.write(data, len) == len;
    f.close();
    if (ok) {
        LittleFS.remove(path);
        ok = LittleFS.rename("/save.tmp", path);
    }
    return ok;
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
    drawText(tft, "music-hairclip", tft.width() / 2, tft.height() / 2);
}

void coverDrawSaved(TFT_eSPI &tft)
{
    if (!fsReady || !LittleFS.exists(COVER_PATH)) {
        drawPlaceholder(tft);
        return;
    }
    String title, artist;
    if (LittleFS.exists(SONG_PATH)) {
        fs::File song = LittleFS.open(SONG_PATH, "r");
        title = song.readStringUntil('\n');
        artist = song.readStringUntil('\n');
        song.close();
    }
    fs::File f = LittleFS.open(COVER_PATH, "r");
    size_t len = f.size();
    uint8_t *buf = len <= COVER_MAX_BYTES ? (uint8_t *)ps_malloc(len) : nullptr;
    bool ok = buf && f.read(buf, len) == len;
    f.close();
    if (ok) {
        JpegInfo info = readJpegInfo(buf, len);
        ok = info.check == JpegCheck::Ok && drawNowPlaying(tft, buf, len, info.width, info.height, title, artist);
    }
    free(buf);
    if (!ok) {
        drawPlaceholder(tft);
    }
}

const char *coverShowAndSave(TFT_eSPI &tft, const uint8_t *jpeg, size_t len, const String &rawTitle,
                             const String &rawArtist)
{
    String title = cleanField(rawTitle), artist = cleanField(rawArtist);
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
    if (!drawNowPlaying(tft, jpeg, len, info.width, info.height, title, artist)) {
        return "Couldn't decode the image.";
    }
    if (fsReady) {
        writeFile(COVER_PATH, jpeg, len);
        if (title.length() > 0 || artist.length() > 0) {
            String song = title + "\n" + artist + "\n";
            writeFile(SONG_PATH, (const uint8_t *)song.c_str(), song.length());
        } else {
            LittleFS.remove(SONG_PATH);  // an old Shortcut that sends only the cover
        }
    }
    return nullptr;
}
