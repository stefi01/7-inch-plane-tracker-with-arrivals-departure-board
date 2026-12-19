# Airport Board — 7 inch Waveshare

Firmware for the Airport Board 7 inch screen (Waveshare ESP32-S3-Touch-LCD-7, 800×480, GT911 touch). Map, planes, and the BOARD arrivals/departures board.

This repo is the update feed that screen reads. Buyers do not need Arduino to take a Wi-Fi update.

It is not FAA equipment and not for navigation.

This is the Waveshare **7 inch** board. It is not the 4.3 inch Freenove screen. Do not install a 4.3 inch bin on this screen.

## If you bought one

The panel must already be on Wi-Fi (2.4 GHz).

1. On the screen: **SETUP → ABOUT**
2. Tap **CHECK**
3. If a newer version is listed, tap **INSTALL**
4. Leave USB power connected until it reboots

The screen downloads `ota/ws7.bin` from this repository and writes it by itself.

Published firmware version: **3.70**

## Files

| Path | What it is |
| --- | --- |
| `ota/version_ws.txt` | One line, the latest version (`3.70`) |
| `ota/ws7.bin` | Firmware image CHECK / INSTALL flashes |
| `bins/` | Bootloader, partitions, boot_app0, app bin + flash addresses for Espressif Flash Download Tool |
| `FLASH-TOOL-SETTINGS.txt` | Flash tool SPI / mode notes |
| `ARDUINO-SETTINGS.txt` | Arduino IDE Tools menu for this board |
| `Airport-Board-User-Manual.pdf` | Buyer manual |
| `airport_7/` | Sketch + map headers |
| `libraries/` | ArduinoJson, GFX Library for Arduino, TJpg_Decoder used to build this bin |

`ota/version_ws.txt` and `ota/ws7.bin` must stay on branch `main` under `ota/`.

Wi-Fi and HTTP come with the esp32 board package. They are not required under `libraries/`.

## Flash with the download tool

See `bins/flash addresses.txt` and `FLASH-TOOL-SETTINGS.txt`. Load all four bins at the listed addresses.

## Publish a new version (shop)

1. Bump `HFS_VER` in `airport_7/airport_7.ino` and the same number in `ota/version_ws.txt`.
2. Arduino IDE: **Sketch → Export compiled Binary** (with the Tools settings in `ARDUINO-SETTINGS.txt`).
3. Copy the exported app `.bin` to `ota/ws7.bin`.
4. Refresh `bins/` from the same build (bootloader, partitions, boot_app0, app) and keep addresses in sync.
5. Push to `main`.

The screen looks up:

- `https://raw.githubusercontent.com/stefi01/7-inch-plane-tracker-with-arrivals-departure-board/main/ota/version_ws.txt`
- `https://raw.githubusercontent.com/stefi01/7-inch-plane-tracker-with-arrivals-departure-board/main/ota/ws7.bin`

This repository must stay **public** or CHECK / INSTALL will fail on buyer units.

## Support

Etsy message the shop if CHECK fails, INSTALL stops, or the screen stays black after an update. Have the version from **SETUP → ABOUT** ready.
