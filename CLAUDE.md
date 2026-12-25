# CLAUDE.md

ESPHome configuration for an ESP32 that runs a PID loop for a Rancilio Silvia boiler: TSIC 306 probes in, solid state relay out, Home Assistant over the encrypted native API, ESPHome OTA for firmware updates. See `README.md` for hardware, entities, safety behaviour and setup. The previous Arduino/PlatformIO firmware is tagged `v1-arduino`.

## Layout

- `rancilio-silvia.yaml`: the whole device config, as a package without name or secrets. Pins, defaults and the overtemperature cutoff are `substitutions` at the top.
- `local.yaml`: device file that builds the working copy.
- `builder/`: device files for the ESPHome Device Builder: the stub that pulls the package from GitHub at a tag, and the starter firmware for the v1 migration.
- `bench.yaml`: overlay that simulates sensor faults. Never leave it installed on a machine in use.
- `secrets.yaml.sample`: template for the gitignored `secrets.yaml`.
- `.claude/skills/release/`: the `/release` skill, started by the user only. It runs the affected bench checks, tags `main` and flashes the device. Tags are never moved, and the `ref: vX.Y.Z` in the builder stub is a placeholder to keep.

## Build

- Validate: `esphome config local.yaml`
- Compile: `esphome compile local.yaml` (ESP-IDF framework)
- Flash (USB first, OTA afterwards) and follow logs: `esphome run local.yaml`, `esphome logs local.yaml`
- `secrets.yaml` is gitignored. Create it from `secrets.yaml.sample` before building; never commit it.

## Safety invariants

- The ESP is always on; the machine's mains switch isn't visible to it. The device keeps the v1 flash layout, so the firmware must stay under 1310720 bytes.
- The `heater_gate` template output is the only writer of the `ssr_pwm` output. Every safety decision lives in it; don't add another path to the SSR.
- The boiler sensor's `timeout` filter must stay the last filter (it turns silence into NaN; `clamp` after it would turn NaN into a bound).
- The overtemperature cutoff is a substitution and must never become an entity.
- Changes are validated on the bench with the machine switched off or the SSR disconnected from mains (checklist in `README.md`); there are no unit tests.
