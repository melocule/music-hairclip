#pragma once

#include <stddef.h>
#include <stdint.h>

#include "TFT_eSPI.h"

// Album cover: checks, draws and saves the JPEG sent by the iPhone Shortcut.

// The cover is a square the height of the screen, centred left to right.
static const uint16_t COVER_SIZE = 170;
static const size_t COVER_MAX_BYTES = 100 * 1024;  // a 170x170 JPEG is ~10 KB

// Mounts the flash file system. Call once in setup().
void coverBegin();

// Draws the saved cover, or a placeholder if none has been sent yet.
void coverDrawSaved(TFT_eSPI &tft);

// Checks `jpeg`, draws it and, if that worked, saves it to flash so it's
// shown again after the clip is turned off and on. Returns nullptr on
// success, or a short message saying what was wrong.
const char *coverShowAndSave(TFT_eSPI &tft, const uint8_t *jpeg, size_t len);
