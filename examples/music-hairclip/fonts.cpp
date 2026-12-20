#include "fonts.h"

#include "font_hand_body.h"
#include "font_hand_song.h"
#include "font_hand_title.h"

#include "Lowercase.h"

void useTitleFont(TFT_eSPI &tft)
{
    tft.loadFont(HAND_FONT_TITLE);  // replaces whichever font was loaded
}

void useSongFont(TFT_eSPI &tft)
{
    tft.loadFont(HAND_FONT_SONG);
}

void useBodyFont(TFT_eSPI &tft)
{
    tft.loadFont(HAND_FONT_BODY);
}

void drawText(TFT_eSPI &tft, const String &text, int x, int y)
{
    tft.drawString(toLowerUtf8(text.c_str()).c_str(), x, y);
}
