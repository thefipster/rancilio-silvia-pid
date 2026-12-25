# Rancilio Silvia PID

An [ESPHome](https://esphome.io) PID controller for the Rancilio Silvia boiler. An ESP32 reads the boiler temperature from a TSIC 306 probe and switches the heating element through a solid state relay (SSR). It holds the boiler within about one degree Celsius.

Home Assistant discovers the device automatically over the encrypted ESPHome native API. You don't need any YAML on the Home Assistant side. Regulation runs entirely on the device: it keeps heating safely when WiFi or Home Assistant is down, and every setting persists on the device.

**ESP32 only.** The last Arduino/PlatformIO firmware (MQTT based) is tagged [`v1-arduino`](https://github.com/thefipster/rancilio-silvia-pid/tree/v1-arduino).

## Table of Contents

- [Hardware](#hardware)
- [Setup and flashing](#setup-and-flashing)
- [Home Assistant entities](#home-assistant-entities)
- [How the control works](#how-the-control-works)
- [Tuning](#tuning)
- [Safety](#safety)
- [Bench checklist](#bench-checklist)
- [Contributing](#contributing)
- [Thanks and Credits](#thanks-and-credits)
- [License](#license)

## Hardware

| Part | Pin | Notes |
|---|---|---|
| ESP32 NodeMCU-32S | | Always on: has its own 5 V supply that the machine's mains switch or socket doesn't cut |
| TSIC 306 boiler probe | GPIO34 | ZACwire, external Vcc. GPIO34 is input-only and has **no internal pull-up**, so the bus needs an external one |
| TSIC 306 group-head probe | GPIO26 | ZACwire, external Vcc. Display only |
| Solid state relay | GPIO13 | Switches the heating element, up to about 1.3 kW. The SSR must be rated for it |

The TSIC 306 probes measure accurately up to 150 °C. An SSR switches fast without wear or clicking.

Pins, defaults and the overtemperature cutoff are `substitutions` at the top of [`rancilio-silvia.yaml`](rancilio-silvia.yaml). Change them there to match your wiring.

## Setup and flashing

The repo holds the whole config, without secrets. A small device file adds the name, WiFi and API key:

| File | Use |
|---|---|
| [`rancilio-silvia.yaml`](rancilio-silvia.yaml) | The device config, loaded as a package |
| [`builder/rancilio-silvia.yaml`](builder/rancilio-silvia.yaml) | Device file for the ESPHome Device Builder. Pulls the config from GitHub at a pinned tag |
| [`builder/starter.yaml`](builder/starter.yaml) | First firmware when coming from v1. Can't heat |
| [`local.yaml`](local.yaml) | Device file that builds your working copy |
| [`bench.yaml`](bench.yaml) | Overlay that simulates sensor faults for the [bench checklist](#bench-checklist) |

**With the Device Builder:** create a device named `rancilio-silvia`, add the secrets listed in `secrets.yaml.sample`, and paste `builder/rancilio-silvia.yaml` into it. Replace `vX.Y.Z` in `ref` with the [latest tag](https://github.com/thefipster/rancilio-silvia-pid/tags). To update, bump `ref` and install. In Claude Code, `/release` runs the affected [bench checks](#bench-checklist), tags the latest `main` and does this update through the Home Assistant MCP server.

**On the command line:**

1. Install ESPHome (`pip install esphome`).
2. Copy `secrets.yaml.sample` to `secrets.yaml` and fill in your values. Generate the API encryption key with `openssl rand -base64 32`. `secrets.yaml` is gitignored: never commit it.
3. Check the config: `esphome config local.yaml`
4. Flash and follow the logs: `esphome run local.yaml`. Use the serial port the first time and the network afterwards.

In Home Assistant, accept the discovered device and enter the API encryption key. The same key encrypts and protects OTA updates.

The TSIC driver is the external component [xs5871/esphome-tsic](https://github.com/xs5871/esphome-tsic), pinned to a commit in the config.

### Migrating from v1

You can flash over the air. Keep the machine switched off, with only the ESP powered, until the bench checklist has passed.

1. Build `builder/starter.yaml` in the Device Builder and download the **OTA** binary, not the factory one. It must be under 1.25 MB (1310720 bytes), the app slot size of the v1 flash layout. OTA updates keep that layout, so the limit applies to later firmware too.
2. Upload it at `http://<device>/update`. If the device can't join your WiFi, it opens the hotspot `Rancilio Silvia Rescue`. If that doesn't appear either, flash over USB.
3. Once the device is online, replace the starter with `builder/rancilio-silvia.yaml`, set `ref` to the latest tag and install it wirelessly.

v2 creates new entities. In Home Assistant, delete the old MQTT sensors, the `input_number` helpers, the statestream config and the related automations. The MQTT broker and the `rancilio/*` topics are no longer used by this device.

## Home Assistant entities

| Entity | Type | Notes |
|---|---|---|
| Boiler | climate | Target temperature (80–100 °C, 0.5 °C steps, default 92 °C), mode HEAT/OFF, current temperature |
| Boiler temperature | sensor (°C) | |
| Group head temperature | sensor (°C) | Display only |
| Heater | binary sensor | Actual SSR state |
| PID output | sensor (%) | Raw PID output before the heater gate |
| Fault | binary sensor (problem) | Overtemperature latched, or no valid boiler reading |
| Kp, Ki, Kd | number (config) | PID gains |
| Duty cap | number (config) | Maximum heater duty above coldstart |
| Coldstart temperature | number (config) | Full power below this |
| Autotune | button (config) | Starts the PID autotuner |
| Reset fault | button | Clears the overtemperature latch, see [Safety](#safety) |
| WiFi signal, Uptime, Firmware version, Restart | diagnostics | |

The target temperature and all config numbers are stored on the device and restored after a reboot.

## How the control works

```
TSIC boiler ─► Boiler temperature ─► PID climate ─► heater gate ─► slow PWM (5 s) ─► SSR
                      │                                  ▲
                      └─► ≥ 130 °C: latch fault ─────────┘
TSIC group head ─► Group head temperature (display only)
```

- The boiler probe is read every 0.5 s. The PID computes on every accepted reading, so 0.5 s is the loop rate.
- The probe signal is sometimes disturbed, and some corrupt readings pass the probe's parity check. A boiler reading more than 5 °C (`boiler_max_step`) away from the last accepted one is therefore dropped until 3 readings in a row (`boiler_jump_readings`) agree on it (the jump check). The log shows each dropped reading. Smaller single errors are removed by a median over 3 readings.
- The PID output (0–1) goes to the **heater gate**. The gate is the only thing that drives the SSR. It decides, in this order:
  1. Fault latched, boiler reading invalid, boiler at the cutoff, or the coldstart or duty cap number has no value → off
  2. Climate mode OFF → off
  3. Boiler below the coldstart temperature → full power (coldstart boost, bypasses the PID and the duty cap)
  4. Otherwise → PID output × duty cap
- The SSR is switched time-proportionally over a 5 s period. A level of 0.2 means 1 s on, 4 s off.
- The machine's mains switch or socket is the real on/off switch; the ESP stays on. While the machine is off, the ESP sees a cold boiler and asks for heat, so **Heater** can read on although no power flows. Heating starts when the machine is switched on.
- Power-cycling the ESP always starts in HEAT, even without WiFi or Home Assistant. When the ESP restarts itself (WiFi outage, crash, update, Restart button), it keeps the last mode.

## Tuning

The defaults are converted from v1: Kp 0.055, Ki 0.255, Kd 0, duty cap 0.2. Coldstart is 75 °C (v1: 85 °C), because the boiler keeps climbing by up to about 16 °C after full power stops. The gains are v1's divided by 1000, because v1's output range was 0–1000 ms and this one is 0–1. Expect some retuning.

- Change **Kp / Ki / Kd** in Home Assistant. Each change applies to the PID at once and is stored on the device.
- **Duty cap** trades heat-up speed against overshoot: the 1.3 kW element easily overshoots the small boiler.
- **Coldstart temperature** sets where the full-power boost stops.
- **Autotune** lets the device find gains. When it finishes, the results are written into Kp/Ki/Kd so they persist. Gains outside 0–1 (`pid_gain_max`) are clamped, and the log says so. Autotune output still goes through the heater gate, so the fault latch and the duty cap apply. With the 5 s PWM period and the duty cap, treat the results as a starting point. Start autotune near the target temperature: below coldstart the boost still gives full power.

The PID output sensor in the Home Assistant history is the best way to judge the tuning.

## Safety

All safety decisions sit in the heater gate between the PID and the SSR. Nothing upstream can bypass it: not Home Assistant, not autotune.

| ID | Behaviour |
|---|---|
| S1 | When the boiler reading is invalid (no usable reading for more than 2 s, `sensor_timeout`, or none at all since boot), the heater is off and **Fault** is on. Readings that fail the parity check or the jump check count as missing. Heating resumes on its own once valid readings return. |
| S2 | When the boiler reaches **130 °C** (`overtemp_cutoff`), the heater switches off immediately and the fault is **latched**. The boiler heats far slower than the jump check allows, so the check doesn't delay this for a normal rise. A sudden jump to the cutoff is confirmed first, which adds 1 s. If the readings never agree, S1 switches the heater off. **Reset fault** clears it only while the boiler reads valid and below 120 °C (cutoff minus `overtemp_reset_margin`). Any ESP restart also clears it, but switching the machine off doesn't. At or above the cutoff the heater stays off even after a restart. |
| S3 | The cutoff is fixed in the firmware (`overtemp_cutoff` substitution). Home Assistant cannot change it. |
| S4 | Heating never depends on WiFi, Home Assistant or OTA. The device doesn't reboot when Home Assistant is absent. A long WiFi outage triggers ESPHome's standard WiFi reboot, after which mode, target and tuning are restored. |
| S5 | After boot, the SSR stays off until the first valid boiler reading, which takes 3 readings that agree. The climate then runs with the restored target and tuning: in HEAT after a power cycle, in the last mode after the ESP restarted itself. |
| S6 | All of the above is enforced in one place, the heater gate. The sensor filters only decide which boiler readings are valid. |

Two supplies feed the machine. **Unplug both the machine and the ESP supply before opening it.**

## Bench checklist

Run this with the machine **switched off** at the socket and at its own switch, so the heater has no power, or with the SSR disconnected. Load the `bench.yaml` overlay: it adds **Bench temperature offset**, which shifts the boiler reading, **Bench corrupt readings**, which makes the next two boiler readings 150 °C too high, and **Bench sensor loss**, which silences the boiler probe. In the Device Builder, use `files: [rancilio-silvia.yaml, bench.yaml]`. Watch **Heater** and the logs.

- Both probes read plausible values.
- Sensor loss on: Heater goes off within about 2 s and Fault turns on. Off: heating recovers (S1).
- Restart with sensor loss on: Heater stays off and Fault is on (S1, S5).
- Press Bench corrupt readings: the log shows two dropped readings, Boiler temperature doesn't spike and Fault stays off (S2).
- Offset the boiler to 130 °C or more: Heater goes off and stays off. Reset fault is refused at 120 °C or more and works below (S2).
- The cutoff isn't exposed as any Home Assistant entity (S3).
- Stop Home Assistant or block the API: the output keeps switching, and there's no reboot after more than 15 minutes (S4).
- Below coldstart the duty is 100 %. Above coldstart it is at most the duty cap.
- Change Kp/Ki/Kd, the duty cap, coldstart and the target, then restart: the values are restored and applied (S5).
- Set the climate to OFF and press Restart: it stays OFF. Power-cycle the ESP: it is in HEAT (S5).
- Autotune output still respects the gate and the duty cap (S6).

Then install the normal config without the overlay. The overlay can't show how a real broken probe wire behaves, or that the SSR switches off, so stay beside the machine for the first heat-up, with water in the boiler. Cut the mains if the boiler passes 110 °C, or keeps climbing while Heater is off.

## Contributing

Please feel free to dive in! [Open an issue](https://github.com/thefipster/rancilio-silvia-pid/issues/new) or submit PRs.

## Thanks and Credits

- [tripplefox](https://github.com/tripplefox/TsicSensor) for the TSIC sensor library (MIT) used by the v1 firmware.
- [xs5871/esphome-tsic](https://github.com/xs5871/esphome-tsic) for the TSIC external component (0BSD) used by this firmware.

## License

MIT © thefipster
