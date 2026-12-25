# Bench checks

Run the bench checklist items of the `README.md` that step 4 listed, on firmware with simulated faults. The checklist says
what must happen; this file says how to do it with the tools. The bench firmware misjudges the real temperature, so the
machine stays off from the first flash here until the release is installed.

## Install the bench firmware

1. With one `edit_config`, set `ref` to the target ref and `files` to `[rancilio-silvia.yaml, bench.yaml]`. Then run
   `validate_config`.
2. `compile`, and check the size as in step 6 of the skill.
3. Check that the machine is off and the device online, then `install` and follow both jobs. If the install comes back
   deferred, `cancel_job` it.
4. Note mode, target and tuning. If the climate is OFF, set it to HEAT and put it back after the checks. With a cold boiler
   and no fault, **Heater** must be on; otherwise "Heater goes off" proves nothing.

If any of this fails, set `ref` back to the previous ref and `files` to `[rancilio-silvia.yaml]`, report, and stop.

## Run the items

- **Controls**: the bench entities belong to the same Home Assistant device as the climate. Use `call_action` with
  `switch.turn_on`, `number.set_value` and `button.press`.
- **Timing**: read `last_changed` of the entities with `render_template`; it is precise enough for the 2 s limit. Read in a
  separate call after the wait, and check in the result that the action came before the reading.
- **Logs**: `get_logs` blocks, shows only lines from after it connects, and times out at 30 s. For an item that needs the
  log, let a background agent call it once with `duration: 20` and `level: WARN`, and trigger the event about 9 s later.
- **Restart**: only once **Uptime** is above 60 s. A lower **Uptime** afterwards proves that it restarted.
- **Offsets**: set them from the current boiler temperature, so that it reads about 135 °C (latch), 125 °C (reset refused)
  and 115 °C (reset works).
- **Items out of reach**, such as cutting the ESP's power or stopping Home Assistant: ask the user for the result.

## Finish

Set the offset to 0 and sensor loss to off, clear the fault, and restore anything else you changed. Then set `files` back to
`[rancilio-silvia.yaml]`. The bench firmware keeps running until step 8 replaces it.

Done when every listed item has passed. If one fails, still do the finish, set `ref` back to the previous ref, and stop before
the tag. Show the result, say that the bench firmware is still running and the machine must stay off, and offer to flash the
previous ref.
