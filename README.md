# spotify-hairclip

A wearable hair clip built around a tiny ESP32-S3 display board.

## Parts

| Part | Notes |
| --- | --- |
| ESP32-S3 | [LilyGO T-Display-S3](https://github.com/Xinyuan-LilyGO/T-Display-S3) board with a 1.9" built-in screen |
| 320 mAh LiPo battery | Plugs into the board's battery connector |
| Hair clip attachment | Acrylic board, metal hair clip, charm |

## Building

This project uses [PlatformIO](https://platformio.org/). Open the folder in VS Code with the PlatformIO extension, pick an environment in [platformio.ini](platformio.ini), and upload to the board over USB-C.

## Credits

Based on LilyGO's [T-Display-S3](https://github.com/Xinyuan-LilyGO/T-Display-S3) repository (MIT license). Their original documentation is kept in [README_LILYGO.md](README_LILYGO.md) ([中文](README_CN.md)).
