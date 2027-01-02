<div align="center">





https://github.com/user-attachments/assets/2c4a3d0f-0a7e-430c-baca-b105019ef93a





# ESPHome voice assistant and Home Assistant remote for the LilyGO T-Embed CC1101

**Turn a knob or just say it. One small device for the whole home.**

[![Install from the browser](https://img.shields.io/badge/INSTALL%20FROM%20THE%20BROWSER-7AF0C4?style=for-the-badge&logo=googlechrome&logoColor=black)](https://michalzaniewicz.github.io/esphome-lilygo-t-embed-cc1101-va/)

[![Build](https://img.shields.io/github/actions/workflow/status/MichalZaniewicz/esphome-lilygo-t-embed-cc1101-va/build.yml?branch=main&style=flat-square&label=build&logo=github)](https://github.com/MichalZaniewicz/esphome-lilygo-t-embed-cc1101-va/actions)
[![ESPHome 2026.10+](https://img.shields.io/badge/ESPHome-2026.10%2B-000000?style=flat-square&logo=esphome&logoColor=white)](https://esphome.io)
[![Home Assistant](https://img.shields.io/badge/Home%20Assistant-Assist-18BCF2?style=flat-square&logo=homeassistant&logoColor=white)](https://www.home-assistant.io/voice_control/)
[![License: MIT](https://img.shields.io/badge/license-MIT-555555?style=flat-square)](LICENSE)

[**Skins**](#six-skins) · [**Languages**](#six-languages) · [**Quick start**](#quick-start) · [**Controls**](#controls) · [**Docs**](docs/) · [**Roadmap**](#roadmap)

</div>

> [!TIP]
> ⭐ **Like it?** A star is real motivation to keep it going.
>
> ☕ Want to say thanks another way? You can [buy me a coffee](https://buymeacoffee.com/zanula).

<div align="center">

[![Star this repo](https://img.shields.io/github/stars/MichalZaniewicz/esphome-lilygo-t-embed-cc1101-va?style=for-the-badge&logo=github&label=STAR%20THIS%20REPO&labelColor=555555&color=ffc107)](https://github.com/MichalZaniewicz/esphome-lilygo-t-embed-cc1101-va) [![Buy me a coffee](https://img.shields.io/badge/BUY%20ME%20A%20COFFEE-FFDD00?style=for-the-badge&logo=buymeacoffee&logoColor=black)](https://buymeacoffee.com/zanula)

</div>

## Your home on a knob

![Turning the knob sets a lamp's brightness and colour, then the heating, the music and the blinds](docs/media/control.webp)

- **No entity list to write.** The device asks Home Assistant what is in your
  home and builds its menu from the answer. Add a label to choose what is shown.
- **Lights, climate, music, covers, fans, switches, scenes and vacuums**, each
  with a screen made for a knob. Humidifiers, water heaters, valves and robot
  mowers too.
- **Sensors at a glance.** Temperature and humidity of every room, then doors,
  windows, leaks and smoke. Whatever is open or wrong moves to the top, in red.
- **Locks and alarms.** One press locks. Unlocking, arming and disarming only
  work while you hold the knob, so nothing opens by accident.
- **The state is live.** Change a lamp somewhere else and the knob knows.
- **The LED ring turns with the knob.** It glows all around in the colour of the
  chosen item, brighter when it is on and red for an open window. A bright spot moves
  with every click and swings into place, and a fast turn leaves a long tail. A press
  spreads over the ring or runs back into the spot, and a red flash means it did not
  work. On a value screen the ring shows the level.

## Replaces the remotes on the table

The device has an infrared transmitter and a receiver, so it learns from the
remote you already have. No list of brands, no codes to look up.

1. Open **Remotes, Add a device** and pick what it is: TV, air conditioner, fan,
   soundbar, set-top box, projector, light or something else.
2. Hold your remote close to the end opposite the knob, and press each button the
   screen asks for. A press of the knob skips one, turning it goes back.
3. Done. Volume, channels and arrows are on the knob, the rest in a list.

The remote of an air conditioner sends all its settings with every press. There
you set your remote to what the screen says, for example cooling at 22 degrees,
and press the knob to keep it.

**Edit** in the menu of a device learns a button again or deletes the device.
Codes stay on the device and work without Wi-Fi. For scripts and voice, Home
Assistant gets an action:

```yaml
action: esphome.t_embed_va_send_remote
data:
  device: TV          # the name on the screen
  key: volume_up      # power, mute, source, ok, cool_22, button_1, ...
```

Infrared goes one way: the device cannot know whether the TV is on. Point the end
opposite the knob at it.

## Ask out loud

![A conversation: listening, thinking, and the answer typed on the screen](docs/media/conversation.webp)

- **The full Assist pipeline** of your Home Assistant, whichever speech and
  language models it uses.
- **On-device wake word** on USB power: Alexa, Okay Nabu, Hey Jarvis or Hey
  Mycroft, picked in Home Assistant.
- **Push to talk** anywhere: hold the knob, speak, let go.
- **Timers** by voice, counted down on the screen and rung on the device.
- **A media player** in Home Assistant, for announcements and music.

## Six skins

![The same visit in the skins: Dial, Vinyl, Flood, Lens, Board and Cosmos](docs/media/skins.webp)

Switch them on the device or in Home Assistant. In **Flood** the home screen is
a landscape that follows your sun and your weather:

<div align="center"><img src="docs/media/sky.webp" width="480" alt="The Flood home screen in the morning, at noon, in the rain, at dusk, at night and in the snow"></div>

## Six languages

![The menu and the assistant in English, Polish, German, Dutch, French and Spanish](docs/media/languages.webp)

English, Polish, German, Dutch, French and Spanish. This is the language of the
screen; the assistant speaks the language of its Assist pipeline. All the words
are in [one table](components/knob_ui/i18n.h), and corrections from native
speakers are very welcome.

<sub>Every screen on this page is a real frame captured from the device, showing a made-up home. The body around it is an illustration.</sub>

## Quick start

**From the browser.** Open the
[install page](https://michalzaniewicz.github.io/esphome-lilygo-t-embed-cc1101-va/)
in Chrome or Edge, connect the device over USB and follow the steps.

**With ESPHome** (2026.10 or newer):

1. Copy [`t-embed-va.yaml`](t-embed-va.yaml), and
   [`secrets.example.yaml`](secrets.example.yaml) as `secrets.yaml`, into one
   folder. Fill in your Wi-Fi and your own API key.
2. Connect the device over USB and run `esphome run t-embed-va.yaml`. Later
   updates go over Wi-Fi.

**Then in Home Assistant:**

1. Add the device under *Settings, Devices & services*.
2. In its options turn on **Allow the device to perform Home Assistant actions**.
   The menu is empty without it.
3. Optional: create the label `remote` and give it to the entities you want on
   the knob, sensors included. Without it you get everything that is visible,
   except switches and scripts, which always need the label. The knob picks up
   changes by itself within about half a minute while its screen is on.

> [!NOTE]
> This replaces the factory firmware. [Back it up first](docs/installation.md#back-up-the-factory-firmware)
> if you may want it back.

## Controls

| | Clock | Menu | Value |
|---|---|---|---|
| **Turn** | Open the menu | Next or previous | Change it |
| **Press** | Talk | Open, or run a scene | On and off; done for heating and settings |
| **Double press** | | | Brightness or colour of a lamp |
| **Hold** | Talk while held | Talk while held; unlock, arm or disarm | Talk while held |
| **Side button** | | Back | Back |

Hold the side button for two seconds to switch the device off, press it or the
knob to wake it. During a conversation or a ringing timer the knob is the volume, and a press
ends it.

## Settings

The last category of the menu. Everything here is kept when the device restarts.

| Setting | What it does |
|---|---|
| **Volume**, **Brightness** | Of the speaker and the screen |
| **Skin**, **Language** | Six of each, also available in Home Assistant |
| **Screen off** | Time without use until the screen switches off on battery, or dims on USB. Automatic: 20 and 45 seconds |
| **Light ring** | Its brightness; at zero it stays dark, even for a timer |
| **Wake word** | Switches listening off. Holding the knob still works |
| **Knob side** | Turns the picture by 180 degrees, for a device with the knob on the left |
| **Knob direction** | Reverses the knob |
| **About** | Battery, Wi-Fi network, IP address and version; turn the knob to page through |

## Make it yours

Change these in `t-embed-va.yaml`:

| Substitution | Default | What it does |
|---|---|---|
| `name`, `friendly_name` | `t-embed-va`, `T-Embed Voice` | The name of the device |
| `language` | `en` | First language: `en`, `pl`, `de`, `nl`, `fr`, `es` |
| `skin` | `0` | First skin: 0 Dial, 1 Vinyl, 2 Flood, 3 Lens, 4 Board, 5 Cosmos |
| `device_label` | `remote` | The Home Assistant label that puts an entity on the knob |
| `weather_entity` | empty | A weather entity; empty takes the first one in Home Assistant |
| `battery_sleep_after` | `10min` | On battery: time without use before the device goes to sleep |
| `battery_empty_voltage` | `3.3` | On battery: below this voltage it goes to sleep at once |
| `battery_capacity` | `1300` | Capacity in mAh, change it if you put in another battery |
| `name_...` | English | Entity names in Home Assistant, see [`base/core.yaml`](base/core.yaml) |

## Roadmap

- [x] Voice, timers, the remote, skins, languages
- [x] Battery life. On battery the wake word is off, the screen switches off
      after 20 seconds and the device sleeps after 10 minutes without use. Asleep
      it draws about 0.5 mA
- [x] Infrared remotes, learned from the originals
- [ ] NFC tags
- [ ] CC1101 sub-GHz radio

The last two are not supported yet, although the hardware is there.

## More

- [Installation, backup and updates](docs/installation.md)
- [Hardware notes and pins](docs/hardware.md)
- [How it works](docs/architecture.md)
- [Troubleshooting](docs/troubleshooting.md)
- [Changelog](CHANGELOG.md)

## Credits

[ESPHome](https://esphome.io) and [LVGL](https://lvgl.io) do the heavy lifting.
Sounds come from the [Home Assistant Voice PE](https://github.com/esphome/home-assistant-voice-pe),
wake words from [microWakeWord](https://github.com/kahrendt/microWakeWord),
icons from [Material Design Icons](https://pictogrammers.com/library/mdi/),
type is Red Hat Display, Outfit and Barlow Condensed, pins are from
[LilyGO's repository](https://github.com/Xinyuan-LilyGO/T-Embed-CC1101).

An independent project, not made or endorsed by LilyGO. [MIT](LICENSE).
