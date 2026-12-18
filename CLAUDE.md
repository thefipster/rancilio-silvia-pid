# CLAUDE.md

ESP32 firmware (PlatformIO, Arduino framework, C++) that runs a PID loop for a Rancilio Silvia boiler: TSIC 306 probes in, solid state relay out, MQTT for telemetry and control, ElegantOTA for firmware updates. See `README.md` for hardware, MQTT topics, and setup.

## Layout

- `src/`: application code (`main.cpp`, `PidController`, `MqttInterface`)
- `include/`: config headers (`Pins.h`, `Defaults.h`, `StateModel.h`) and the `*.h.sample` templates
- `lib/`: local libraries (`MqttConnection`, `WifiConnection`, `TsicSensor`)

## Build

- Build: `pio run`
- Flash over USB: `pio run -t upload`; serial monitor: `pio device monitor` (115200 baud)
- `include/Credentials.h` and `include/MqttConfig.h` are gitignored. Create them from the `.sample` files before building; never commit them.

## Agent skills

### Issue tracker

Issues and specs are tracked in GitHub Issues for `thefipster/rancilio-silvia-pid`, via the `gh` CLI. See `docs/agents/issue-tracker.md`.

### Triage labels

The five default triage labels (`needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`), plus `needs-grilling` and `spec`. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: `GLOSSARY.md` and `docs/adr/` at the repo root. See `docs/agents/domain.md`.
