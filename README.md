# ESP32 + dual MAX7219 LED matrix

Starter firmware for an ESP32 driving two cascaded 8x8 MAX7219 matrix modules. The demo scrolls a message across both modules.

## Hardware assumptions

- ESP32 development board using the Arduino framework.
- Two 8x8 MAX7219 modules daisy-chained (DOUT of module 1 to DIN of module 2).
- Module layout/type: FC-16. If your board uses a different layout, change `HARDWARE_TYPE` in `src/main.cpp` to the matching `MD_MAX72XX` type.

## Wiring (default VSPI pins)

| MAX7219 module | ESP32 |
| --- | --- |
| VCC | 5V / VIN (use a supply sized for the display) |
| GND | GND |
| DIN | GPIO 23 (MOSI) |
| CLK | GPIO 18 (SCK) |
| CS / LOAD | GPIO 5 |

Connect both modules' power and ground in parallel; chain only the data output to the next module's data input. Keep grounds common. Do not power the matrices from a GPIO pin. Check your module's logic-level requirements and use level shifting if needed.

## Build and upload

Install PlatformIO, then from this repository run:

```sh
pio run
pio run --target upload
pio device monitor
```

Adjust the upload port in `platformio.ini` or pass `--upload-port` if PlatformIO does not detect the board.

## Customize

- Edit the message and scroll speed in `src/main.cpp`.
- Set `BRIGHTNESS` from 0 to 15; the starter value is intentionally low.
- Confirm the module type before increasing brightness or leaving the display unattended.
