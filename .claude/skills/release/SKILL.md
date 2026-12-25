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
- On the device, change only the `ref` line of its config and the firmware. Mode, target, tuning and Reset fault belong to
  the user.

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
  step 6.

## 4. Confirm

Show the user:

- version, commit, and what changed for the machine, with the reason for the version level
- the tag message: one line, in the style of the existing tags
- the device, its previous ref and the new one
- the items of the README's bench checklist that the changes since the previous ref affect

Then ask one question: do they approve compiling, pushing this tag and flashing the device, have those bench checks passed,
and is the machine switched off? Neither the bench result nor the mains switch is visible to you, so take both from their
answer.

Done when the user has said yes to all of it. If they pick another version, use it.

## 5. Compile the target ref

1. Set `ref` to the target ref with `edit_config`, then run `validate_config`.
2. `compile`, and follow the job with `get_job` until it ends.
3. Read the firmware size from the job output. It must be under 1310720 bytes. Compare the byte count itself: the percentage
   in the output can refer to a larger partition than the device has.

If any of this fails, or the size isn't in the output, set `ref` back to the previous ref, report, and stop. No tag exists
yet, so the version stays free.

## 6. Tag

Check with `list_devices` that the device is still online; if not, restore the previous ref and stop. Then tag the confirmed
commit and push only that tag:

```
git tag -a <version> <sha> -m "<message>"
git push origin refs/tags/<version>
```

A pushed tag is final. A later fix gets a new version.

## 7. Install

1. Set `ref` to the tag and run `validate_config`.
2. Check once more that the device is online, then `install`. Follow the compile job and the upload job until both end. If
   the install comes back deferred, `cancel_job` it and stop.

## 8. Verify

Wait until the device has been up for more than 60 s. Before that, a crashing firmware can still be rolled back to the old
one by the bootloader. Then check all of these:

- `list_devices`: online, and `deployed_config_hash` equals `expected_config_hash`.
- `render_template` with the template below: the hash in **Firmware version** is that same hash, **Uptime** (seconds) fits a
  single restart since the flash, **Fault** is off, and both temperatures are plausible.
- `get_logs` for 30 s: no crash, no reboot, no repeating error. A single `tsic` "Failed to read data" that clears with the
  next reading is normal for these probes.

```
{% set c = states.climate | map(attribute='entity_id') | select('search', 'rancilio_silvia') | first %}
{% for e in device_entities(device_id(c)) %}{{ e }} = {{ states(e) }}
{% endfor %}
```

Done when every check has a result.

## 9. Report

Give the version, the previous ref and the result of each check. Remind the user that **Heater** can read on while the
machine is off, and to stay beside the machine for the first heat-up as the README's bench section describes.

## If step 7 or 8 fails

Leave the tag in place, show what failed with the relevant output, and ask how to go on:

- **Upload failed**: the device should still run the old firmware; confirm it with the hash in **Firmware version**. Offer to
  retry.
- **Installed but a check failed**: offer to flash the previous ref. That is another flash, so it needs its own yes, with the
  machine off. If **Fault** is on or a temperature is implausible, tell the user first to keep the machine off.
