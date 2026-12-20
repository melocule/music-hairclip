#pragma once

#include <stddef.h>
#include <stdint.h>

// Reads just enough of a JPEG file's headers to check it before decoding:
// its width and height, and whether it's "baseline" (the common kind) or
// "progressive". The chip's built-in decoder only handles baseline JPEGs.
//
// Pure logic with no Arduino dependencies; see test/test_jpeg_info.

enum class JpegCheck {
    Ok,
    NotJpeg,       // doesn't start with the JPEG signature (FF D8)
    Progressive,   // a progressive JPEG; the decoder can't read these
    Unsupported,   // another JPEG variant the decoder can't read
    NoSize,        // ended before the part that says the image size
};

struct JpegInfo {
    JpegCheck check = JpegCheck::NoSize;
    uint16_t width = 0;
    uint16_t height = 0;
};

// A JPEG is a series of "markers": FF, a type byte, then (for most types) a
// 2-byte length and that many bytes of data. The image size lives in the
// "start of frame" (SOFn) marker; its type byte also says baseline or not.
inline JpegInfo readJpegInfo(const uint8_t *data, size_t len) {
    JpegInfo info;
    if (len < 4 || data[0] != 0xFF || data[1] != 0xD8) {
        info.check = JpegCheck::NotJpeg;
        return info;
    }
    size_t i = 2;
    while (i + 4 <= len) {
        if (data[i] != 0xFF) {
            info.check = JpegCheck::NotJpeg;  // lost track of the markers
            return info;
        }
        uint8_t type = data[i + 1];
        if (type == 0xFF) {  // padding byte; skip it
            i++;
            continue;
        }
        if (type == 0xD8 || (type >= 0xD0 && type <= 0xD7) || type == 0x01) {
            i += 2;  // markers with no length/data
            continue;
        }
        size_t segLen = ((size_t)data[i + 2] << 8) | data[i + 3];
        bool isFrame = type >= 0xC0 && type <= 0xCF && type != 0xC4 && type != 0xC8 && type != 0xCC;
        if (isFrame) {
            if (i + 9 > len) {
                return info;  // NoSize
            }
            info.height = ((uint16_t)data[i + 5] << 8) | data[i + 6];
            info.width = ((uint16_t)data[i + 7] << 8) | data[i + 8];
            if (type == 0xC0 || type == 0xC1) {
                info.check = JpegCheck::Ok;
            } else if (type == 0xC2) {
                info.check = JpegCheck::Progressive;
            } else {
                info.check = JpegCheck::Unsupported;
            }
            return info;
        }
        if (type == 0xDA || type == 0xD9) {
            return info;  // image data or end of file before any size: NoSize
        }
        i += 2 + segLen;
    }
    return info;  // NoSize
}
