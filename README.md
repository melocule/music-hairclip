# music-hairclip

A wearable hair clip built around a tiny ESP32-S3 display board.

## Parts

| Part | Notes |
| --- | --- |
| ESP32-S3 | [LilyGO T-Display-S3](https://github.com/Xinyuan-LilyGO/T-Display-S3) board with a 1.9" built-in screen |
| 320 mAh LiPo battery | Plugs into the board's battery connector |
| Hair clip attachment | Acrylic board, metal hair clip, charm |

## Using it

| Button | Hold it to… |
| --- | --- |
| Top | Turn the clip on or off (hold 2 seconds). A short tap does nothing, so bumping the clip won't wake it. |
| Bottom | Change the screen brightness. 0% to 100% takes 3 seconds; each hold goes the opposite way from the last. |

The clip remembers its brightness while it's off. If the buttons are the wrong way round on your clip, swap the two `#define` lines near the top of [music-hairclip.ino](examples/music-hairclip/music-hairclip.ino).

"Off" is the chip's deep sleep: the screen is powered down and the board draws very little from the battery while it waits for a button.

## Building

This project uses [PlatformIO](https://platformio.org/). Open the folder in VS Code with the PlatformIO extension and upload to the board over USB-C. The firmware lives in [examples/music-hairclip](examples/music-hairclip) and is the default environment in [platformio.ini](platformio.ini).

Run the unit tests on your computer (no board needed):

```bash
pio test -e native
```

## Credits

Based on LilyGO's [T-Display-S3](https://github.com/Xinyuan-LilyGO/T-Display-S3) repository (MIT license). Their original documentation is kept in [README_LILYGO.md](README_LILYGO.md) ([中文](README_CN.md)).
