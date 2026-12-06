---
name: fm1-safe-iteration
description: Develop and test one AMB+ FM1 feature in JIANT, with host/browser tests and a human test card, without touching or flashing physical hardware.
---

# Safe AMB+ iteration
1. Read project `AGENTS.md`, `ROADMAP.md`, `GLOBAL_GENERATORS.md` and pinned JIANT `BUILDING.md`.
2. Log exact base commit and scope; make a fresh Git branch/worktree. Write targeted tests before coding.
3. Implement one small change; do not modify bootloader or flash sectors. A new layout needs explicit migration review.
4. Build the firmware and select checks for the changed paths as described in AGENTS.md. For player-facing changes, use the interaction review below. Use audio, timing or storage checks when the feature touches those paths.
5. Record source SHA, firmware SHA256, resource deltas and a low-volume human acceptance procedure. Produce a filled `MILESTONE_TEST_CARD.md`.
6. Output `FLASH STATUS: NOT AUTHORISED` until owner explicitly authorizes manual installation after backup and recovery checks.

Never flash, reset, erase, power-cycle or recover a device from this skill. Browser simulation is not proof of FM1 compatibility.

## Review a player-facing change

Use the [control guide](../../../ambplus/CONTROLS.md#interaction-pattern-for-new-features) and the nearest shipping page as the design reference. Describe the player’s action and what they expect to see or hear. Map each physical control before assigning a new shortcut.

Walk the normal route into the feature on the packaged emulator. Turn the real control mappings, try the neighboring modes and return to the starting page. For staged changes, browse during playback, cancel once and apply once. Use the same confirmation state for the REC light and footer. Check that REC pulses with a valid proposal, clears after Apply or Cancel, and stays solid during recording. Check which event changes playback and how the screen communicates that event.

Inspect the actual LCD frames, including the longest relevant value and an unused knob slot if present. Verify selected and playing rows, contrast in the supported themes, and footer wrapping. Read HOME + EDIT in the same states. Record the concrete route and outcome on the handoff card so someone can repeat it.
