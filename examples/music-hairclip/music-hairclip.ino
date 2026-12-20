// music-hairclip firmware.
//
// Top button:    hold 2 seconds to turn the clip on or off.
// Bottom button: hold to change brightness (0% to 100% takes 3 seconds).
//                Each hold goes the opposite way from the last one.
//
// The board has no real power switch, so "off" means deep sleep: the screen
// and its power rail are switched off and the chip draws only microamps,
// waiting for the top button. A press wakes the chip, but it only turns on
// if the button is still held after 2 seconds; a short tap (e.g. bumping the
// clip) puts it straight back to sleep.

#include "Arduino.h"
#include "TFT_eSPI.h" /* Please use the TFT library provided in the library. */
#include "driver/rtc_io.h"
#include "BrightnessRamp.h"
#include "HoldDetector.h"
#include "OneButton.h" /* https://github.com/mathertel/OneButton */
#include "pin_config.h"

// The product has two screen variants; this init sequence supports both.
#define LCD_MODULE_CMD_1

// Which physical button does what. PIN_BUTTON_1 (GPIO 0) is the one
// labelled BOOT on the board; PIN_BUTTON_2 is GPIO 14. If they're the wrong
// way round on your clip, swap these two lines.
#define PIN_POWER_BUTTON      PIN_BUTTON_2
#define PIN_BRIGHTNESS_BUTTON PIN_BUTTON_1

static const uint32_t POWER_HOLD_MS = 2000;
static const uint32_t BRIGHTNESS_SWEEP_MS = 3000;  // 0% to 100%
static const uint8_t BRIGHTNESS_MAX = 16;          // the backlight chip's top level

// RTC_DATA_ATTR keeps this in memory that stays powered during deep sleep,
// so the clip turns back on at the brightness you left it at.
RTC_DATA_ATTR uint8_t savedBrightness = BRIGHTNESS_MAX;

TFT_eSPI tft = TFT_eSPI();
// OneButton watches the power button while the clip is on and reports a long press.
OneButton powerButton(PIN_POWER_BUTTON, true);
BrightnessRamp *brightnessRamp = nullptr;  // created in setup()
uint8_t shownBrightness = 0;

#if defined(LCD_MODULE_CMD_1)
typedef struct {
    uint8_t cmd;
    uint8_t data[14];
    uint8_t len;
} lcd_cmd_t;

lcd_cmd_t lcd_st7789v[] = {
    {0x11, {0}, 0 | 0x80},
    {0x3A, {0X05}, 1},
    {0xB2, {0X0B, 0X0B, 0X00, 0X33, 0X33}, 5},
    {0xB7, {0X75}, 1},
    {0xBB, {0X28}, 1},
    {0xC0, {0X2C}, 1},
    {0xC2, {0X01}, 1},
    {0xC3, {0X1F}, 1},
    {0xC6, {0X13}, 1},
    {0xD0, {0XA7}, 1},
    {0xD0, {0XA4, 0XA1}, 2},
    {0xD6, {0XA1}, 1},
    {0xE0, {0XF0, 0X05, 0X0A, 0X06, 0X06, 0X03, 0X2B, 0X32, 0X43, 0X36, 0X11, 0X10, 0X2B, 0X32}, 14},
    {0xE1, {0XF0, 0X08, 0X0C, 0X0B, 0X09, 0X24, 0X2B, 0X22, 0X43, 0X38, 0X15, 0X16, 0X2F, 0X37}, 14},
};
#endif

// Buttons connect the pin to ground, so pressed == LOW.
static bool isPressed(int pin)
{
    return digitalRead(pin) == LOW;
}

// The backlight chip is set by pulsing its pin: each LOW-HIGH pulse steps it
// down one level, wrapping from 1 back to 16. Holding the pin LOW turns it
// off. Adapted from LilyGO's factory example (examples/factory/factory.ino).
// value: 0 = off, 1..16 = dimmest..brightest.
static void setBrightness(uint8_t value)
{
    static uint8_t level = 0;  // what the chip is at now (0 = off)
    const uint8_t steps = BRIGHTNESS_MAX;
    if (value == 0) {
        digitalWrite(PIN_LCD_BL, LOW);
        delay(3);  // held LOW long enough, the chip switches off
        level = 0;
        return;
    }
    if (level == 0) {
        digitalWrite(PIN_LCD_BL, HIGH);  // the chip starts at full brightness
        level = steps;
        delayMicroseconds(30);
    }
    int from = steps - level;
    int to = steps - value;
    int num = (steps + to - from) % steps;
    for (int i = 0; i < num; i++) {
        digitalWrite(PIN_LCD_BL, LOW);
        digitalWrite(PIN_LCD_BL, HIGH);
    }
    level = value;
}

static void powerOff()
{
    Serial.println("Powering off");

    // Screen off right away, so the user sees it worked and lets go.
    digitalWrite(PIN_LCD_BL, LOW);
    tft.writecommand(0x10);  // ST7789 "sleep in"
    digitalWrite(PIN_POWER_ON, LOW);

    // Wake is "power button LOW", so sleeping while it's still held would
    // wake the chip immediately. Wait for release first.
    while (isPressed(PIN_POWER_BUTTON)) {
        delay(10);
    }
    delay(50);  // let the button contacts settle

    // Keep the screen power and backlight pins driven low while asleep.
    gpio_hold_en((gpio_num_t)PIN_POWER_ON);
    gpio_hold_en((gpio_num_t)PIN_LCD_BL);
    gpio_deep_sleep_hold_en();

    // Keep the power button pulled up during sleep so it reads HIGH until
    // pressed, and wake when it goes LOW.
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    rtc_gpio_pullup_en((gpio_num_t)PIN_POWER_BUTTON);
    rtc_gpio_pulldown_dis((gpio_num_t)PIN_POWER_BUTTON);
    esp_sleep_enable_ext1_wakeup(1ULL << PIN_POWER_BUTTON, ESP_EXT1_WAKEUP_ANY_LOW);

    Serial.flush();
    esp_deep_sleep_start();  // never returns; waking restarts at setup()
}

// Called after a button woke the chip. Returns only if the button stays held
// for POWER_HOLD_MS; otherwise goes back to sleep.
static void requireHoldToPowerOn()
{
    HoldDetector wakeHold(POWER_HOLD_MS);
    wakeHold.beginHold(0);  // the press started when the chip woke (millis 0)
    while (true) {
        bool pressed = isPressed(PIN_POWER_BUTTON);
        if (wakeHold.update(pressed, millis())) {
            return;  // held long enough: turn on
        }
        if (!wakeHold.isHolding()) {
            powerOff();  // released too soon: back to sleep
        }
        delay(10);
    }
}

static void initDisplay()
{
    pinMode(PIN_POWER_ON, OUTPUT);
    digitalWrite(PIN_POWER_ON, HIGH);

    tft.begin();
#if defined(LCD_MODULE_CMD_1)
    for (uint8_t i = 0; i < (sizeof(lcd_st7789v) / sizeof(lcd_cmd_t)); i++) {
        tft.writecommand(lcd_st7789v[i].cmd);
        for (int j = 0; j < (lcd_st7789v[i].len & 0x7f); j++) {
            tft.writedata(lcd_st7789v[i].data[j]);
        }
        if (lcd_st7789v[i].len & 0x80) {
            delay(120);
        }
    }
#endif
    tft.setRotation(3);
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("music-hairclip", tft.width() / 2, tft.height() / 2, 4);

    pinMode(PIN_LCD_BL, OUTPUT);
    // If it was turned off at 0%, come back at full so you can see it's on.
    if (savedBrightness == 0) {
        savedBrightness = BRIGHTNESS_MAX;
    }
    shownBrightness = savedBrightness;
    setBrightness(shownBrightness);
}

void setup()
{
    // Run the processor at 80 MHz instead of the default 240 MHz to save
    // battery. That's plenty for drawing to the screen, and Wi-Fi still works.
    setCpuFrequencyMhz(80);
    Serial.begin(115200);

    // Undo the sleep-time settings from powerOff() so the pins work normally.
    gpio_deep_sleep_hold_dis();
    gpio_hold_dis((gpio_num_t)PIN_POWER_ON);
    gpio_hold_dis((gpio_num_t)PIN_LCD_BL);
    rtc_gpio_deinit((gpio_num_t)PIN_POWER_BUTTON);
    pinMode(PIN_POWER_BUTTON, INPUT_PULLUP);
    pinMode(PIN_BRIGHTNESS_BUTTON, INPUT_PULLUP);

    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT1) {
        requireHoldToPowerOn();
    }
    // Otherwise this is a fresh start (battery connected, USB plugged in or
    // reset pressed), so turn on straight away.

    Serial.println("Powered on");
    initDisplay();

    // The button that turned us on is probably still held. Wait for it to be
    // released before OneButton starts watching, or it would count this same
    // press as a new long press and turn us straight back off.
    while (isPressed(PIN_POWER_BUTTON)) {
        delay(10);
    }

    powerButton.setPressTicks(POWER_HOLD_MS);
    powerButton.attachLongPressStart(powerOff);

    brightnessRamp = new BrightnessRamp(BRIGHTNESS_MAX, BRIGHTNESS_SWEEP_MS, shownBrightness);
}

void loop()
{
    powerButton.tick();

    uint8_t level = brightnessRamp->update(isPressed(PIN_BRIGHTNESS_BUTTON), millis());
    if (level != shownBrightness) {
        setBrightness(level);
        shownBrightness = level;
        savedBrightness = level;
    }

    delay(10);
}
