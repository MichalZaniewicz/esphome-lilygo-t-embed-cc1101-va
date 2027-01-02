# Changelog

## 1.3.0 (2027-01-02)

- Infrared remotes: the new category "Remotes" learns the buttons of a TV, an air
  conditioner, a fan, a soundbar, a set-top box, a projector, a light or anything
  else, and sends them again
- Volume, channels, speed, brightness and the arrows of a remote work with the knob
- The Home Assistant action `esphome.<name of the device>_send_remote` sends a
  learned button
- The LED ring behaves like the rim of the knob: lit all around in the colour of the
  chosen item, with a bright spot that moves with every click and swings into place.
  Fast turns leave a long tail, every press gets an answer, and the end of a list or
  a scale blinks

## 1.2.0 (2026-12-27)

- New settings on the knob:
  - Screen off: 10 or 20 seconds, 45 seconds, 2 or 5 minutes, or automatic as before
  - Light ring: its brightness, down to fully off
  - Wake word: on or off
  - Knob side: turns the picture by 180 degrees for a device with the knob on the left
  - Knob direction: normal or reversed
  - About: battery, Wi-Fi network, IP address and version
- The setting "Screen" is now called "Brightness"
- Long words on the value screen are shortened instead of running into the dial

## 1.1.0 (2026-12-27)

- Thermostats hidden behind a group are listed too, each under the name of its room
- The menu follows Home Assistant by itself: a changed label, name or room shows up
  within about half a minute while the screen is on
- New in the menu: sensors (temperature and humidity per room, doors, windows,
  leaks, smoke), locks and alarms, humidifiers, water heaters, valves, robot mowers
- Unlocking, arming and disarming need the knob held down for about a second
- Names that repeat the name of their device are shortened
- The category "Device" is now called "Settings"
- Cosmos: no hard edge in the sky while its colour changes

## 1.0.1 (2026-12-27)

- Cosmos: a smaller, upright battery on the star, so more of its light stays free

## 1.0.0 (2026-12-27)

First public version.

- Voice assistant: wake word, push to talk, timers, media player
- Home Assistant remote with a menu that builds itself from your home
- Six skins and six screen languages
- Install page for the browser; after the install the screen says what to do next,
  first Wi-Fi, then Home Assistant
- A start animation on the screen and the light ring
- During an update over Wi-Fi the screen and the ring show the progress
- Battery on the home screen. Without use on battery, or with an almost empty
  battery, the device goes to sleep instead of running the battery flat; the
  radio also saves power there. Asleep it draws about 0.5 mA, and the knob or the
  side button wakes it
