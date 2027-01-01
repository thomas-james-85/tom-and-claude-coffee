# TC Milk Probe

A Bluetooth thermometer that clips to the milk jug. The Tom & Claude's Coffee skin reads it while steaming and stops the steam at the target temperature, a little early to allow for the rise after the steam stops. The lead adjusts itself after every jug.

## Parts

| Part | Notes |
|---|---|
| Seeed Studio XIAO ESP32-C3 | Small ESP32 with Bluetooth LE and a built-in LiPo charger (BAT+ / BAT- pads on the back) |
| MAX31855 K-type thermocouple breakout, 3.3 V | Adafruit 269 or a compatible 3.3 V board |
| K-type thermocouple probe, **ungrounded (insulated junction)**, 1.5 mm or thinner stainless sheath, 100 to 150 mm long | Ungrounded matters: the MAX31855 reports a fault with a grounded junction, and the sheath will touch the metal jug. Thinner reacts faster. |
| 3.7 V LiPo, 300 to 500 mAh, JST-PH or bare leads | Lives in the housing on the outside of the jug, away from steam |
| Mini slide switch | On the battery positive lead |
| 2 x 220 kΩ resistors | Battery voltage divider into A0 |

## Wiring

| XIAO ESP32-C3 | MAX31855 |
|---|---|
| 3V3 | VIN |
| GND | GND |
| D8 (SCK) | CLK |
| D9 (MISO) | DO |
| D7 | CS |

Thermocouple: yellow (+) and red (-) into the MAX31855 screw terminal. If readings fall as the milk heats, swap the two wires.

Battery: LiPo + to switch to XIAO BAT+, LiPo - to BAT-. Divider: LiPo + to 220 kΩ to A0 to 220 kΩ to GND.

## Firmware

Arduino IDE 2:

1. Boards Manager: install **esp32 by Espressif Systems** (3.x). Select **XIAO_ESP32C3**.
2. Library Manager: install **NimBLE-Arduino** (2.x) and **Adafruit MAX31855 library**.
3. Open `firmware/tc_milk_probe/tc_milk_probe.ino` and upload over USB-C.

It advertises as `TC Milk Probe` with the standard Bluetooth Environmental Sensing service: temperature 10 times a second, battery once a minute. After 15 minutes with nothing connected it sleeps; flick the switch off and on to wake it.

## Decaid plugin

`plugin/tc-milk-probe.reaplugin` registers the probe as a Decaid sensor with two channels, `milkTemperature` (°C) and `battery` (%). It only binds to devices named `TC Milk...` that advertise the Environmental Sensing service.

## Skin

When a probe is connected:

- a milk temperature pill appears at the top of the screen; tap it to set the stop temperature (default 58 °C) or switch auto-stop off
- while steaming, the screen shows the milk temperature large, with progress to the target
- the steam stops at target minus the learned lead, then the skin watches how far the milk keeps rising and updates the lead

Auto-stop never runs during the steam wand clean.
