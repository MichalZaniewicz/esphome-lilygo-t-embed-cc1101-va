# Hardware notes

LilyGO T-Embed CC1101: ESP32-S3, 16 MB flash, 8 MB octal PSRAM, a 320x170
screen, a rotary knob, eight LEDs, a microphone, a speaker and a battery.

| Part | Pins |
|---|---|
| Peripheral power | GPIO15 high, before anything else |
| Screen (ST7789V, SPI) | SCK 11, MOSI 9, MISO 10, CS 41, DC 16, backlight 21 |
| Knob | A 4, B 5, press 0, also wakes from deep sleep |
| Side button | 6, also wakes from deep sleep |
| LEDs (WS2812) | 14 |
| Microphone (PDM) | clock 39, data 42 |
| Speaker (MAX98357, I2S) | BCLK 46, LRCLK 40, data 7 |
| I2C | SDA 8, SCL 18: BQ27220 gauge 0x55, BQ25896 charger 0x6B |
| Radio (CC1101) | CS 12, GDO0 3, GDO2 38, antenna switch 47 and 48 |
| SD card | CS 13 |
| Infrared, at the end opposite the knob | TX 2, RX 1 |

## Good to know

- **Charging.** The charger starts at more than the 600 mA LilyGO recommends, and
  its watchdog would bring that back. The firmware switches the watchdog off and
  keeps setting 512 mA. Leave that `interval:` in place.
- **Fuel gauge.** The BQ27220 keeps its settings in RAM and starts at 3000 mAh
  after a flat battery. `board.h` writes the right capacity when it differs.
- **Deep sleep.** The screen, the microphone and NFC stay powered. Before it
  sleeps, the firmware sends the screen its own sleep command and holds the pins
  15, 21, 41 and 45. Measured: 0.48 mA.
- **RMT memory.** The ring and the infrared transmitter share 192 symbols, and the
  ring takes them all by default. It uses DMA here, so that infrared can start.
- **Shared SPI.** The radio and the SD card share the bus with the screen, so
  their CS pins are held high from the first moment.
- **Speaker level.** The amplifier plays the average of left and right. A signal
  in one channel only is 6 dB quieter.
- **Screen.** 170x320 with an offset of 35 pixels, BGR, inverted.
