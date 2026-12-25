---
name: release
description: Tag the latest main and install that tag on the Rancilio Silvia through the ESPHome Device Builder.
disable-model-invocation: true
---

# Release

Ship `origin/main` as a version tag and flash it on the machine. The user confirms once, in step 4. After that, run through
to the report; on any failure or surprise, stop and ask.

- **Main checkout**: the first entry of `git worktree list`. Run every git command there.
- **Device tools**: the `esphome-device-builder` and `homeassistant` tools of the `home-assistant` MCP server, for the device
  config `rancilio-silvia.yaml`. If they are missing, stop: a release needs the device.
- **Target ref**: what gets flashed. The full commit SHA until the tag is pushed, the tag afterwards.
- **Machine off**: `switch.kitchen_coffee_machine_socket` is `off` and its power sensor reads 0 W. The ESP has its own supply
  and stays online. Check this right before every flash. If the socket is on or can't be read, ask the user to switch the
  machine off; switching the socket is theirs.
- On the device, change only the `ref` line of its config and the firmware. Mode, target, tuning and Reset fault belong to
  the user. The bench checks in step 5 are the one exception.

## 1. Update main

The main checkout must be on `main` without changes to tracked files. Then run `git fetch origin --tags` and
`git pull --ff-only`. If any of this fails, stop and report the state as you found it.

Done when `HEAD` equals `origin/main`.

## 2. Check the device

- `list_devices`: `rancilio-silvia` must be `online`. The Device Builder queues an install for an offline device and flashes
  it whenever it returns, possibly with the machine on and nobody watching. So offline means stop.
- `get_config` with `with_hash`: note the current `ref` as the **previous ref**. Compare the rest with
  `builder/rancilio-silvia.yaml`, ignoring comments, blank lines and the `ref` value. If they differ (typically a leftover
  `bench.yaml` overlay), show the difference and stop.

## 3. Choose the version

Last tag: `git describe --tags --abbrev=0 --match 'v[0-9]*.[0-9]*.[0-9]*'`. Read the log since then and the full diff of
`rancilio-silvia.yaml`.

- **The file changed**: propose the next version. Judge by the diff, since commit types can be missing or wrong.
  - **Major**: the user has to act: rewiring, new secrets, a changed device file, removed or renamed entities.
  - **Minor**: new entities, new behaviour or changed defaults.
  - **Patch**: fixes.
- **The file is unchanged**: there is nothing to tag. If the previous ref is the last tag, and `deployed_config_hash` equals
  `expected_config_hash`, report that and finish. Otherwise the last tag is the target ref: continue, but skip the tag in
  step 7.

## 4. Confirm

Show the user:

- version, commit, and what changed for the machine, with the reason for the version level
- the tag message: one line, in the style of the existing tags
- the device, its previous ref and the new one
- the items of the README's bench checklist that the changes since the previous ref affect, and which of them you can't run
  yourself
- whether the machine is off

Then ask one question: do they approve flashing the bench firmware and running those checks, and, if all pass, pushing this
tag and flashing the release, with the machine staying off until your report?

Done when the user has said yes to all of it and the machine is off. If they pick another version, use it. If they have
already run the checks on this commit, skip step 5.

## 5. Run the bench checks

If step 4 listed any items, follow [`bench-checks.md`](bench-checks.md).

Done when every listed item has passed and the config has no overlay.

## 6. Compile the target ref

1. Set `ref` to the target ref with `edit_config`, then run `validate_config`.
2. `compile`, and follow the job with `get_job` until it ends.
3. Read the firmware size from the job output. It must be under 1310720 bytes. Compare the byte count itself: the percentage
   in the output can refer to a larger partition than the device has.

If any of this fails, or the size isn't in the output, set `ref` back to the previous ref, report, and stop. No tag exists
yet, so the version stays free. After step 5 the device still runs the bench firmware: say that the machine must stay off,
and offer to flash the previous ref. The same goes for a stop in step 7.

## 7. Tag

Check with `list_devices` that the device is still online; if not, restore the previous ref and stop. Then tag the confirmed
commit and push only that tag:

```
git tag -a <version> <sha> -m "<message>"
git push origin refs/tags/<version>
```

A pushed tag is final. A later fix gets a new version.

## 8. Install

1. Set `ref` to the tag and run `validate_config`.
2. Check once more that the device is online and the machine off, then `install`. Follow the compile job and the upload job
   until both end. If the install comes back deferred, `cancel_job` it and stop.

## 9. Verify

Wait until the device has been up for more than 60 s, when safe mode counts the boot as successful. The bootloader on this
device is too old to roll back an update, so a crashing firmware stays installed. After 10 failed boots, safe mode should
accept another OTA update; if it doesn't, the device needs a flash over USB. Then check all of these:

- `list_devices`: online, and `deployed_config_hash` equals `expected_config_hash`.
- `render_template` with the template below: the hash in **Firmware version** is that same hash, **Uptime** (seconds) fits a
  single restart since the flash, **Fault** is off, and both temperatures are plausible.
- `get_logs` twice for 18 s (a single 30 s call times out): no crash, no reboot, no repeating error. A single `tsic` "Failed
  to read data" that clears with the next reading is normal for these probes.

```
{% set c = states.climate | map(attribute='entity_id') | select('search', 'rancilio_silvia') | first %}
{% for e in device_entities(device_id(c)) %}{{ e }} = {{ states(e) }}
{% endfor %}
```

Done when every check has a result.

## 10. Report

Give the version, the previous ref and the result of each check, the bench checks included. If they ran, mention that the
temperature history now contains simulated values. Remind the user that **Heater** can read on while the machine is off, and
to stay beside the machine for the first heat-up as the README's bench section describes.

## If step 8 or 9 fails

Leave the tag in place, show what failed with the relevant output, and ask how to go on:

- **Upload failed**: the device should still run the firmware from before, which is the bench firmware if step 5 ran; confirm
  it with the hash in **Firmware version**. Offer to retry.
- **Installed but a check failed**: offer to flash the previous ref. That is another flash, so it needs its own yes, with the
  machine off. If **Fault** is on or a temperature is implausible, tell the user first to keep the machine off.
