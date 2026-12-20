#pragma once

#include "TFT_eSPI.h"

// The clip's handwritten font, converted from Nanum Pen Script by
// tools/make_vlw_font.py (anti-aliased, printable ASCII only).
// Each call makes that size the one used by the next drawString().
void useTitleFont(TFT_eSPI &tft);  // 40 px, for headings and the countdown
void useSongFont(TFT_eSPI &tft);   // 32 px, for the song title
void useBodyFont(TFT_eSPI &tft);   // 26 px, for everything else

// Draws text in the loaded font, in lowercase (the clip's style). Use this
// instead of tft.drawString() for anything shown on screen.
void drawText(TFT_eSPI &tft, const String &text, int x, int y);
