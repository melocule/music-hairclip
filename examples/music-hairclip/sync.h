#pragma once

#include <stdint.h>

#include "TFT_eSPI.h"

// The 30-second Wi-Fi window in which the iPhone Shortcut can send a cover.
// Wi-Fi is off at all other times, because it's the biggest battery drain.

static const uint32_t SYNC_WINDOW_MS = 30000;

// Turn Wi-Fi on, join a network from secrets.h and wait for a cover.
// Pressing it again during a window restarts the 30 seconds.
void syncStart(TFT_eSPI &tft);

// Call every loop. Handles uploads, updates the countdown, and turns Wi-Fi
// off when the window ends or a cover arrives.
void syncLoop(TFT_eSPI &tft);
