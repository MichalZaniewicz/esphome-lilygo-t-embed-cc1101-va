# Troubleshooting

**The menu shows only "Device".**
Turn on *Allow the device to perform Home Assistant actions* in the options of
the device in the ESPHome integration, then press **Refresh devices**. If the
label `pilot` exists, only entities that have it are shown.

**A device is missing.**
Without the label, hidden and unavailable entities are left out, media players
need an area, and switches and scripts are never shown. Give the entity the
label. There is also a limit for each kind, for example 24 lights.

**The wake word does not work.**
It listens only on USB power, to save the battery. On battery, hold the knob and
speak. Two satellites with the same wake word in one room compete; give them
different ones.

**The wrong weather, or none.**
Set `weather_entity`, or give the label to the weather entity you want. A new
choice is used after a restart.

**The temperature jumps back.**
Something else in Home Assistant sets it too, usually a schedule.

**Asking for help.**
Open an issue with your ESPHome and Home Assistant versions and the log of
`esphome logs t-embed-va.yaml`. Remove private names from it first.
