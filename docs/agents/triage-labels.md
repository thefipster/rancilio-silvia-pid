# Triage Labels

The skills speak in terms of five canonical triage roles. This file maps those roles to the actual label strings used in this repo's issue tracker.

| Label in mattpocock/skills | Label in our tracker | Meaning                                  |
| -------------------------- | -------------------- | ---------------------------------------- |
| `needs-triage`             | `needs-triage`       | Maintainer needs to evaluate this issue  |
| `needs-info`               | `needs-info`         | Waiting on reporter for more information |
| `ready-for-agent`          | `ready-for-agent`    | Fully specified, ready for an AFK agent  |
| `ready-for-human`          | `ready-for-human`    | Requires human implementation            |
| `wontfix`                  | `wontfix`            | Will not be actioned                     |

When a skill mentions a role (e.g. "apply the AFK-ready triage label"), use the corresponding label string from this table.

## Additional labels

This repo adds two labels on top of the canonical roles:

| Label            | Meaning                                                                                                   |
| ---------------- | --------------------------------------------------------------------------------------------------------- |
| `needs-grilling` | The issue needs a grilling session with the user (`/grilling`) before it can be specified or implemented |
| `spec`           | Groups multiple issues into a bigger feature; applied to the parent spec issue that its sub-issues belong to |

- Apply `needs-grilling` during triage when the request is too ambiguous to resolve by asking for info alone and the user's design decisions must be drawn out first. Remove it once the grilling session has happened and its outcome is recorded on the issue.
- Apply `spec` to the parent issue created by `/to-spec`. Link each ticket that implements part of the spec as a sub-issue of it (see `docs/agents/issue-tracker.md`).

Edit the "Label in our tracker" column to match whatever vocabulary you actually use.
