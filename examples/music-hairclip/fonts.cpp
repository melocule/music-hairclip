#include "fonts.h"

#include "font_hand_body.h"
#include "font_hand_title.h"

void useTitleFont(TFT_eSPI &tft)
{
    tft.loadFont(HAND_FONT_TITLE);  // replaces whichever font was loaded
}

void useBodyFont(TFT_eSPI &tft)
{
    tft.loadFont(HAND_FONT_BODY);
}
