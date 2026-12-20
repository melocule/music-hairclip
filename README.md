# music-hairclip

A wearable hair clip built around a tiny ESP32-S3 display board.

## Parts

| Part | Notes |
| --- | --- |
| ESP32-S3 | [LilyGO T-Display-S3](https://github.com/Xinyuan-LilyGO/T-Display-S3) board with a 1.9" built-in screen |
| 320 mAh LiPo battery | Plugs into the board's battery connector |
| Hair clip attachment | Acrylic board, metal hair clip, charm |

## Using it

| Button | What it does |
| --- | --- |
| Top (BOOT) | **Tap** to sync the album cover from your iPhone (see below). **Hold 2 seconds** to turn the clip off. |
| RST | Press to turn the clip on. |
| Bottom | Hold to change the screen brightness. 0% to 100% takes 3 seconds; each hold goes the opposite way from the last. |

The clip remembers its brightness while it's off. The top button can't turn the clip on: it's the board's BOOT button, and holding it while the chip starts up puts it into firmware-update mode instead.

"Off" is the chip's deep sleep: the screen is powered down and the board draws very little from the battery until RST is pressed.

## Album cover sync

The screen shows the song you're playing in Spotify: the album cover on the left, the title and artist on the right, over a gradient in the cover's main colour. Tap the top button and the clip turns Wi-Fi on for 30 seconds; share the song from Spotify to an iPhone Shortcut in that time and it sends them over. No Spotify login or developer account is needed. Setup, including the Shortcut, is in [docs/iphone-shortcut.md](docs/iphone-shortcut.md).

The cover is saved, so it's still there after turning the clip off and on.

## Building

This project uses [PlatformIO](https://platformio.org/). Open the folder in VS Code with the PlatformIO extension and upload to the board over USB-C. The firmware lives in [examples/music-hairclip](examples/music-hairclip) and is the default environment in [platformio.ini](platformio.ini).

Before uploading, copy [secrets.example.h](examples/music-hairclip/secrets.example.h) to `secrets.h` and fill in your Wi-Fi details (see the [setup guide](docs/iphone-shortcut.md#1-put-your-wi-fi-details-on-the-clip)).

Run the unit tests on your computer (no board needed):

```bash
pio test -e native
```

Run the tests that need the board plugged in over USB:

```bash
pio test -e music-hairclip
```

## Credits

The on-screen handwriting font is converted from [Nanum Pen Script](https://fonts.google.com/specimen/Nanum+Pen+Script) by NHN Corporation, under the [SIL Open Font License](fonts/OFL-NanumPenScript.txt). To regenerate it at other sizes, see [tools/make_vlw_font.py](tools/make_vlw_font.py).

Based on LilyGO's [T-Display-S3](https://github.com/Xinyuan-LilyGO/T-Display-S3) repository (MIT license). Their original documentation is kept in [README_LILYGO.md](README_LILYGO.md) ([中文](README_CN.md)).
