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
| ESP32 NodeMCU-32S | | Powered through the machine's main switch (see [Safety](#safety)) |
| TSIC 306 boiler probe | GPIO34 | ZACwire, external Vcc. GPIO34 is input-only and has **no internal pull-up**, so the bus needs an external one |
| TSIC 306 group-head probe | GPIO26 | ZACwire, external Vcc. Display only |
| Solid state relay | GPIO13 | Switches the heating element, up to about 1.3 kW. The SSR must be rated for it |

The TSIC 306 probes measure accurately up to 150 °C. An SSR switches fast without wear or clicking.

Pins, defaults and the overtemperature cutoff are `substitutions` at the top of [`rancilio-silvia.yaml`](rancilio-silvia.yaml). Change them there to match your wiring.

## Setup and flashing

1. Install ESPHome (`pip install esphome`, or use the ESPHome dashboard add-on).
2. Copy `secrets.yaml.sample` to `secrets.yaml` and fill in your values. Generate the API encryption key with `openssl rand -base64 32`. `secrets.yaml` is gitignored: never commit it.
3. Check the config: `esphome config rancilio-silvia.yaml`
4. First flash over USB: `esphome run rancilio-silvia.yaml` (choose the serial port).
5. Later updates go over the air: `esphome run rancilio-silvia.yaml` (choose the network device). OTA is password protected.
6. In Home Assistant, accept the discovered device and enter the API encryption key.

Logs: `esphome logs rancilio-silvia.yaml`.

The TSIC driver is the external component [xs5871/esphome-tsic](https://github.com/xs5871/esphome-tsic), pinned to a commit in the config.

### Migrating from v1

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

- The boiler probe is read every 0.5 s. The PID computes on every reading, so 0.5 s is the loop rate.
- The PID output (0–1) goes to the **heater gate**. The gate is the only thing that drives the SSR. It decides, in this order:
  1. Fault latched, boiler reading invalid, boiler at the cutoff, or the coldstart or duty cap number has no value → off
  2. Climate mode OFF → off
  3. Boiler below the coldstart temperature → full power (coldstart boost, bypasses the PID and the duty cap)
  4. Otherwise → PID output × duty cap
- The SSR is switched time-proportionally over a 5 s period. A level of 0.2 means 1 s on, 4 s off.
- The climate always boots in HEAT mode. The machine's main switch is the real on/off switch.

## Tuning

The defaults are converted from v1: Kp 0.055, Ki 0.255, Kd 0, duty cap 0.2, coldstart 85 °C. They are v1's gains divided by 1000, because v1's output range was 0–1000 ms and this one is 0–1. Expect some retuning.

- Change **Kp / Ki / Kd** in Home Assistant. Each change applies to the PID at once and is stored on the device.
- **Duty cap** trades heat-up speed against overshoot: the 1.3 kW element easily overshoots the small boiler.
- **Coldstart temperature** sets where the full-power boost stops.
- **Autotune** lets the device find gains. When it finishes, the results are written into Kp/Ki/Kd so they persist. Gains outside 0–1 (`pid_gain_max`) are clamped, and the log says so. Autotune output still goes through the heater gate, so the fault latch and the duty cap apply. With the 5 s PWM period and the duty cap, treat the results as a starting point. Start autotune near the target temperature: below coldstart the boost still gives full power.

The PID output sensor in the Home Assistant history is the best way to judge the tuning.

## Safety

All safety decisions sit in the heater gate between the PID and the SSR. Nothing upstream can bypass it: not Home Assistant, not autotune.

| ID | Behaviour |
|---|---|
| S1 | When the boiler reading is invalid (no data for more than 2 s, `sensor_timeout`, a parity failure, or no reading at all since boot), the heater is off and **Fault** is on. Heating resumes on its own once valid readings return. |
| S2 | When the boiler reaches **130 °C** (`overtemp_cutoff`), the heater switches off immediately and the fault is **latched**. **Reset fault** clears it only while the boiler reads valid and below 120 °C (cutoff minus `overtemp_reset_margin`). A power cycle also clears it. |
| S3 | The cutoff is fixed in the firmware (`overtemp_cutoff` substitution). Home Assistant cannot change it. |
| S4 | Heating never depends on WiFi, Home Assistant or OTA. The device doesn't reboot when Home Assistant is absent. A long WiFi outage triggers ESPHome's standard WiFi reboot, after which target and tuning are restored. |
| S5 | After boot, the SSR stays off until the first valid boiler reading. The climate then runs in HEAT with the restored target and tuning. |
| S6 | All of the above is enforced in one place, the heater gate. |

Boot-in-HEAT assumes the ESP is powered through the machine's main switch. If yours is on permanent power, revisit that.

## Bench checklist

Run this with the SSR **not connected to mains**: watch GPIO13 with an LED or a multimeter.

- Both probes read plausible values. Changing the group-head reading doesn't change the output.
- Unplug the boiler probe: the output goes off within about 2 s and Fault turns on. Plug it back in: heating recovers (S1).
- Boot with the boiler probe unplugged: the output stays off and Fault is on (S1, S5).
- Flash with a temporarily low `overtemp_cutoff` to fake an overtemperature: the output goes off and stays off. Reset fault is refused while hot and works below the margin. A power cycle clears the latch (S2).
- The cutoff isn't exposed as any Home Assistant entity (S3).
- Stop Home Assistant or block the API: the output keeps switching, and there's no reboot after more than 15 minutes (S4).
- Below coldstart the duty is 100 %. Above coldstart it is at most the duty cap.
- Change Kp/Ki/Kd, the duty cap, coldstart and the target in Home Assistant, then reboot: the values are restored and applied, and the climate is in HEAT (S5).
- Autotune output still respects the gate and the duty cap (S6).

## Contributing

Please feel free to dive in! [Open an issue](https://github.com/thefipster/rancilio-silvia-pid/issues/new) or submit PRs.

## Thanks and Credits

- [tripplefox](https://github.com/tripplefox/TsicSensor) for the TSIC sensor library (MIT) used by the v1 firmware.
- [xs5871/esphome-tsic](https://github.com/xs5871/esphome-tsic) for the TSIC external component (0BSD) used by this firmware.

## License

MIT © thefipster
