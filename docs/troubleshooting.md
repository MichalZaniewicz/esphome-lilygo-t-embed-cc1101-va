# Troubleshooting

**The menu shows only "Settings".**
Turn on *Allow the device to perform Home Assistant actions* in the options of
the device in the ESPHome integration, then press **Refresh devices**. If the
label `remote` exists, only entities that have it are shown.

**A device is missing.**
Without the label, hidden and unavailable entities are left out (except hidden
thermostats), media players and sensors need an area, and switches and scripts
are never shown. Of the sensors you get temperature with humidity from the same
device, doors, windows, leaks, smoke and gas. Give anything else the label. There is also a limit for each kind, for example 24 lights.

**The wake word does not work.**
It listens only on USB power, to save the battery. On battery, hold the knob and
speak. Two satellites with the same wake word in one room compete; give them
different ones.

**The screen is black and Home Assistant shows the device as unavailable.**
On battery it goes to sleep after 10 minutes without use (`battery_sleep_after`),
or at once when the battery is almost empty. It says so on the screen before it
switches off, and warns once at 15%. Press the knob or the side button to wake
it. Plugging in USB does not wake it. If the buttons do nothing, connect USB and
press reset.

**The battery percentage is wrong.**
The fuel gauge has to know the capacity. Set `battery_capacity` if you changed
the battery, then let it charge fully once.

**The wrong weather, or none.**
Set `weather_entity`, or give the label to the weather entity you want. A new
choice is used after a restart.

**The temperature jumps back.**
Something else in Home Assistant sets it too, usually a schedule.

**Asking for help.**
Open an issue with your ESPHome and Home Assistant versions and the log of
`esphome logs t-embed-va.yaml`. Remove private names from it first.
