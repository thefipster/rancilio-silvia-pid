# CLAUDE.md

ESPHome configuration for an ESP32 that runs a PID loop for a Rancilio Silvia boiler: TSIC 306 probes in, solid state relay out, Home Assistant over the encrypted native API, ESPHome OTA for firmware updates. See `README.md` for hardware, entities, safety behaviour and setup. The previous Arduino/PlatformIO firmware is tagged `v1-arduino`.

## Layout

- `rancilio-silvia.yaml`: the whole device config. Pins, defaults and the overtemperature cutoff are `substitutions` at the top.
- `secrets.yaml.sample`: template for the gitignored `secrets.yaml`.

## Build

- Validate: `esphome config rancilio-silvia.yaml`
- Compile: `esphome compile rancilio-silvia.yaml` (ESP-IDF framework)
- Flash (USB first, OTA afterwards) and follow logs: `esphome run rancilio-silvia.yaml`, `esphome logs rancilio-silvia.yaml`
- `secrets.yaml` is gitignored. Create it from `secrets.yaml.sample` before building; never commit it.

## Safety invariants

- The `heater_gate` template output is the only writer of the `ssr_pwm` output. Every safety decision lives in it; don't add another path to the SSR.
- The boiler sensor's `timeout` filter must stay the last filter (it turns silence into NaN; `clamp` after it would turn NaN into a bound).
- The overtemperature cutoff is a substitution and must never become an entity.
- Changes are validated on the bench with the SSR disconnected from mains (checklist in `README.md`); there are no unit tests.

## Agent skills

### Issue tracker

Issues and specs are tracked in GitHub Issues for `thefipster/rancilio-silvia-pid`, via the `gh` CLI. See `docs/agents/issue-tracker.md`.

### Triage labels

The five default triage labels (`needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`), plus `needs-grilling` and `spec`. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: `GLOSSARY.md` and `docs/adr/` at the repo root. See `docs/agents/domain.md`.
