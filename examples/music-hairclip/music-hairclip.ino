// music-hairclip firmware.
//
// Power: hold either button for 2 seconds to turn the clip on or off.
//
// The board has no real power switch, so "off" means deep sleep: the screen
// and its power rail are switched off and the chip draws only microamps,
// waiting for a button press. A press wakes the chip, but it only turns on
// if the button is still held after 2 seconds; a short tap (e.g. bumping the
// clip) puts it straight back to sleep.

#include "Arduino.h"
#include "TFT_eSPI.h" /* Please use the TFT library provided in the library. */
#include "driver/rtc_io.h"
#include "HoldDetector.h"
#include "OneButton.h" /* https://github.com/mathertel/OneButton */
#include "pin_config.h"

// The product has two screen variants; this init sequence supports both.
#define LCD_MODULE_CMD_1

static const uint32_t POWER_HOLD_MS = 2000;
static const uint64_t BUTTON_WAKE_MASK = (1ULL << PIN_BUTTON_1) | (1ULL << PIN_BUTTON_2);

TFT_eSPI tft = TFT_eSPI();
// OneButton watches each button while the clip is on and reports a long press.
OneButton button1(PIN_BUTTON_1, true);
OneButton button2(PIN_BUTTON_2, true);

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
static bool anyButtonPressed()
{
    return digitalRead(PIN_BUTTON_1) == LOW || digitalRead(PIN_BUTTON_2) == LOW;
}

static void powerOff()
{
    Serial.println("Powering off");

    // Screen off right away, so the user sees it worked and lets go.
    digitalWrite(PIN_LCD_BL, LOW);
    tft.writecommand(0x10);  // ST7789 "sleep in"
    digitalWrite(PIN_POWER_ON, LOW);

    // Wake is "any button LOW", so sleeping while a button is still held
    // would wake the chip immediately. Wait for release first.
    while (anyButtonPressed()) {
        delay(10);
    }
    delay(50);  // let the button contacts settle

    // Keep the screen power and backlight pins driven low while asleep.
    gpio_hold_en((gpio_num_t)PIN_POWER_ON);
    gpio_hold_en((gpio_num_t)PIN_LCD_BL);
    gpio_deep_sleep_hold_en();

    // Keep the buttons pulled up during sleep so they read HIGH until pressed.
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    rtc_gpio_pullup_en((gpio_num_t)PIN_BUTTON_1);
    rtc_gpio_pulldown_dis((gpio_num_t)PIN_BUTTON_1);
    rtc_gpio_pullup_en((gpio_num_t)PIN_BUTTON_2);
    rtc_gpio_pulldown_dis((gpio_num_t)PIN_BUTTON_2);
    esp_sleep_enable_ext1_wakeup(BUTTON_WAKE_MASK, ESP_EXT1_WAKEUP_ANY_LOW);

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
        bool pressed = anyButtonPressed();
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
    digitalWrite(PIN_LCD_BL, HIGH);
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
    rtc_gpio_deinit((gpio_num_t)PIN_BUTTON_1);
    rtc_gpio_deinit((gpio_num_t)PIN_BUTTON_2);
    pinMode(PIN_BUTTON_1, INPUT_PULLUP);
    pinMode(PIN_BUTTON_2, INPUT_PULLUP);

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
    while (anyButtonPressed()) {
        delay(10);
    }

    button1.setPressTicks(POWER_HOLD_MS);
    button2.setPressTicks(POWER_HOLD_MS);
    button1.attachLongPressStart(powerOff);
    button2.attachLongPressStart(powerOff);
}

void loop()
{
    button1.tick();
    button2.tick();
    delay(10);
}
