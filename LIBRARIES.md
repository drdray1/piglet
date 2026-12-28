# Arduino libraries

Install via the Arduino IDE Library Manager
(`Sketch → Include Library → Manage Libraries…`).

## Core (always required)

| Library | Author | Notes |
|---|---|---|
| Adafruit SSD1306 | Adafruit | OLED display |
| Adafruit GFX Library | Adafruit | OLED graphics |
| Adafruit BusIO | Adafruit | I²C/SPI shim for the Adafruit libs |
| TinyGPSPlus | Mikal Hart | GPS NMEA parsing |
| ArduinoJson | Benoit Blanchon | WebUI `/status.json` etc. |

(The T-Dongle C5 variant swaps the SSD1306 driver for the Adafruit ST7735/ST7789
library — see the T-Dongle section in the README. On the C5 it needs
**NimBLE-Arduino installed to compile at all**, whatever `bleEnabled` is set to:
`PIGLET_HAS_BLE` keys off the chip's `CONFIG_BT_ENABLED`, so the observer is
built in and `bleEnabled` only gates it at runtime.)

## Waveshare C6 port only

| Library | Author | Notes |
|---|---|---|
| LovyanGFX | lovyan03 | ST7789 panel driver for `waveshareDisplayMiniPiglet/`. Not used by any other firmware; without it that sketch fails with `fatal error: LovyanGFX.hpp: No such file or directory`. |

## BLE (wardriving and Wardrive Go bridge)

| Library | Author | Version | Notes |
|---|---|---|---|
| NimBLE-Arduino | h2zero | **2.x** (releases use 2.5.1) | Passive BLE observer **and** the Wardrive Go GATT bridge. Required at compile time on BT-capable chips even when `bleEnabled=false`, because `PIGLET_HAS_BLE` keys off `CONFIG_BT_ENABLED`. |

NimBLE-Arduino 2.x is required (the API differs from 1.x — time parameters are in
milliseconds, `onResult` takes a `const NimBLEAdvertisedDevice*`). The default
NimBLE configuration works; advanced users can trim flash by building NimBLE in
observer-only mode (see `piglet_bluetooth_implementation.md` §5).

> BLE is present on every current Piglet SoC (ESP32-S3 / C5 / C6). The code is
> guarded by `PIGLET_HAS_BLE`, derived from the Arduino core's `CONFIG_BT_ENABLED`,
> so a hypothetical BT-less target drops all BLE code automatically.
