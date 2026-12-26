# How it works

```
base/core.yaml              hardware, voice, timers, power: plain ESPHome
components/knob_ui/
  knob_ui.h                 model, input, animation and the Dial skin
  skins.h                   Machine, Flood and Lens
  i18n.h                    every word on the screen, in six languages
t-embed-va.yaml             the file you keep
firmware/t-embed.yaml       the image of the install page
dev/                        recorder and renderer of the videos
```

## Where the device list comes from

ESPHome devices cannot list the entities of Home Assistant. They can call an
action and have Home Assistant answer with a rendered template. The firmware
calls `recorder.get_statistics` for an empty period, which changes nothing, and
passes a template that lists the entities: id, name, area, what they support.
It then subscribes to the state of each one. That is why the device needs the
permission to perform Home Assistant actions.

## Drawing

The whole UI is one LVGL object with its own draw callback. Large shapes and
gradients are painted into an RGB565 buffer with ordered dithering, because 16
bits band badly on dark gradients. Text and lines go through LVGL. An animation
redraws only what moves, and an idle screen redraws nothing.

## Adding a language

Add a code, a name, a column to the table and a date format in `i18n.h`, and the
code to the `lang_select` options in `core.yaml`.

## Adding a skin

Derive the look from the hooks used in `skins.h` (`draw_home_`, `draw_wheel_`,
`draw_adjust_`, `draw_voice_`). Input and state are shared by all skins.

## Recording the videos

`dev/recorder.yaml` adds a made-up home and an HTTP server to the firmware. The
clock of the UI then moves only between frames, so a recording is smooth at any
Wi-Fi speed. Add it to the packages of your own config:

```yaml
packages:
  recorder: !include dev/recorder.yaml
```

```
python dev/record.py <device ip> recordings
python dev/render.py recordings docs/media
```

The server has no password. Install your normal firmware when you are done.
