# Installation

## Back up the factory firmware

Optional, and only possible before the first install. With the device on USB and
[esptool](https://docs.espressif.com/projects/esptool/) installed:

```
esptool --chip esp32s3 --port COM5 read-flash 0x0 0x1000000 factory.bin
```

Replace `COM5` with your port (`/dev/ttyACM0` on Linux). To go back:

```
esptool --chip esp32s3 --port COM5 write-flash 0x0 factory.bin
```

## Download mode

If the port does not show up or the install does not start, hold the knob down,
press the reset button and let go of the knob. When the install is done, press
reset once more if the screen stays dark.

## From the browser

Use the [install page](https://michalzaniewicz.github.io/esphome-lilygo-t-embed-cc1101-va/)
in Chrome or Edge. New builds then show up in Home Assistant as an update of the
**Firmware** entity.

## With ESPHome

Copy `t-embed-va.yaml` and `secrets.example.yaml` (as `secrets.yaml`) into one
folder, fill in the secrets and run:

```
esphome run t-embed-va.yaml
```

The core is fetched from GitHub on every build, so running it again is also how
you update.

## Home Assistant

1. Add the discovered device. If you built it yourself, it asks for the
   encryption key from your `secrets.yaml`.
2. Open the options of the device in the ESPHome integration and turn on
   **Allow the device to perform Home Assistant actions**. It is used to read the
   device list and to switch your devices.
3. Pick the Assist pipeline and the wake word on the device page.
4. New labels and devices show up by themselves within about half a minute while
   the screen is on. **Refresh devices** on the device page does it at once.
