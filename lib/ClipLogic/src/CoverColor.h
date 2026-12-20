#pragma once

#include <stdint.h>

// Picks a background colour from the album cover, like Spotify's "now
// playing" screen: the cover's most vivid colour, darkened so white text
// stays readable, fading towards black at the bottom.
//
// Feed it every pixel of the cover, then ask for the gradient's two ends.
// Pure logic with no Arduino dependencies; see test/test_cover_color.

struct Rgb {
    uint8_t r, g, b;
};

class CoverColor {
public:
    void add(uint8_t r, uint8_t g, uint8_t b) {
        uint8_t mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
        uint8_t mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
        // Vivid colours count most: weight by saturation (how far from grey)
        // squared, ignoring very dark pixels, whose colour is mostly noise.
        uint32_t sat = mx == 0 ? 0 : (uint32_t)(mx - mn) * 255 / mx;
        uint32_t w = mx < 40 ? 0 : sat * sat / 255;
        sum_[0] += (uint64_t)r * w;
        sum_[1] += (uint64_t)g * w;
        sum_[2] += (uint64_t)b * w;
        weight_ += w;
        plain_[0] += r;
        plain_[1] += g;
        plain_[2] += b;
        count_++;
    }

    // The cover's main colour: the vivid-weighted average, or the plain
    // average for a black-and-white (or nearly grey) cover.
    Rgb mainColor() const {
        if (count_ == 0) {
            return {0, 0, 0};
        }
        // Less than ~2% of the full possible weight: treat as grey.
        if (weight_ * 50 < (uint64_t)count_ * 255) {
            return {(uint8_t)(plain_[0] / count_), (uint8_t)(plain_[1] / count_), (uint8_t)(plain_[2] / count_)};
        }
        return {(uint8_t)(sum_[0] / weight_), (uint8_t)(sum_[1] / weight_), (uint8_t)(sum_[2] / weight_)};
    }

    // Top of the gradient: the main colour with its brightest channel set
    // to `topMax`, so the colour reads clearly but white text stays legible.
    Rgb top(uint8_t topMax = 150) const { return withMax(mainColor(), topMax); }

    // Bottom of the gradient: the same hue, nearly black.
    Rgb bottom(uint8_t bottomMax = 30) const { return withMax(mainColor(), bottomMax); }

    // Colour `y` pixels down a gradient `height` tall (e.g. behind a line
    // of text, so its smooth edges blend into the right shade).
    static Rgb blend(Rgb a, Rgb b, int y, int height) {
        if (height <= 1) {
            return a;
        }
        if (y < 0) y = 0;
        if (y > height - 1) y = height - 1;
        int t = height - 1;
        return {(uint8_t)((a.r * (t - y) + b.r * y) / t), (uint8_t)((a.g * (t - y) + b.g * y) / t),
                (uint8_t)((a.b * (t - y) + b.b * y) / t)};
    }

    static uint16_t to565(Rgb c) { return ((c.r & 0xF8) << 8) | ((c.g & 0xFC) << 3) | (c.b >> 3); }

private:
    static Rgb withMax(Rgb c, uint8_t target) {
        uint8_t mx = c.r > c.g ? (c.r > c.b ? c.r : c.b) : (c.g > c.b ? c.g : c.b);
        if (mx == 0) {
            return {(uint8_t)(target / 5), (uint8_t)(target / 5), (uint8_t)(target / 5)};  // black cover: dark grey
        }
        return {(uint8_t)(c.r * target / mx), (uint8_t)(c.g * target / mx), (uint8_t)(c.b * target / mx)};
    }

    uint64_t sum_[3] = {0, 0, 0};
    uint64_t weight_ = 0;
    uint64_t plain_[3] = {0, 0, 0};
    uint32_t count_ = 0;
};
