#pragma once

#include <stddef.h>
#include <stdint.h>

#include "TFT_eSPI.h"

// Now-playing screen: the album cover on the left, the song title and artist
// on the right, over a gradient in the cover's main colour. Checks, draws and
// saves what the iPhone Shortcut sends.

// The cover is a square the height of the screen. It sits on the left, or in
// the middle when there's no song title or artist to show beside it.
static const uint16_t COVER_SIZE = 170;
static const size_t COVER_MAX_BYTES = 100 * 1024;  // a 170x170 JPEG is ~10 KB

// Mounts the flash file system. Call once in setup().
void coverBegin();

// Draws the saved cover, or a placeholder if none has been sent yet.
void coverDrawSaved(TFT_eSPI &tft);

// Checks `jpeg`, draws it with `title` and `artist` (either may be empty)
// and, if that worked, saves all three to flash so they're shown again after
// the clip is turned off and on. Returns nullptr on success, or a short
// message saying what was wrong.
const char *coverShowAndSave(TFT_eSPI &tft, const uint8_t *jpeg, size_t len, const String &title,
                             const String &artist);
