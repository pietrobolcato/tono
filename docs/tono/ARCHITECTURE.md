# Tono architecture

Tono runs inside JIANT on the FM-1. The AMBPLUS build uses the same hardware abstraction, audio engine and persistence layer as the upstream firmware.

- The instrument UI, layer model and orchestration live in `firmware/src/amb_native.c`. Each of the four layers has its own role, patch, envelopes, modulation and sequence.
- The Generate page combines rhythm, phrase and interplay policies independently of the selected patches. Auto Travel can also evolve harmony, sounds, roles and generator settings. Garden synthesis and effects run as shared modules.
- `firmware/src/a22/` contains the A22 DSP ports. `eng_amb_sample.c` handles factory samples and recorded takes. The USB recording companion lives in `ambplus/sampler/`.
- `firmware/src/amb_zen.h` cycles through Train Ride, Contour, Compass and Afterglow. The score in `amb_afterglow.h` combines recent voice gates with an estimate of the next three bars. Theme, startup, and HOME navigation share the firmware renderer.
- `amb_zen_compass.h` draws the live Compass in two RGB565 strips. Only the background stars drift with time. Position easing for the route is shared with the GLO map. Five display-only envelopes smooth the energy and four layer amplitudes independently of wave phase. Drawing never advances the musical random state.
- In Endless, `amb_journey_fx.h` compares each generated layer with its starting role and patch or the most recent manual replacement. Auto FX smooths per-effect offsets at control rate. A return of the same role and patch restores the original treatment. Edits protect individual effect groups and LFO slots. The performance offsets stay out of saves and leave shared delay feedback, EQ cuts and output trim intact.
- In Tono, `amb_clock` runs the layer sequencer. The AMBPLUS build skips the unused JIANT six-track pattern scan in `seq_tick` and retains the shared timing and input work.
- Host tests exercise production C code with simulated I/O. The native FM-1 emulator runs the packaged firmware. Use [the optimisation checks](../../.agents/skills/fm1-optimisation-gate/SKILL.md) for changes that can affect audio headroom.

## Saved playback and the second core

An automatic one-core lock can survive firmware updates. A clean boot can retry the worker once for each of two specific recorded faults. The USB update fault from 0.99.5-opt uses the TRIED and WAIT=3 marker. The separate 1.2-opt Auto notification fault requires the exact matching log and the previous automatic lock state. It spends its own attempt with WAIT=2 and GOOD set on the fallback. The matcher in `cpu_safe.c` requires the complete record. A known one-core watchdog line can stand in only when both settings records pass their CRC checks, the previous one carries the matching fault and only the log differs. Manual single-core choices, REC at startup, unrelated faults and failed boot guards prevent a trial. Tono saves and verifies the one-core fallback before starting the worker. Interrupted trials remain on one core.

A remembered instrument can cross from one role to another. Auto now reports that as a role change, as it does during outward travel. It uses patch IDs only within one bank. The display checks the queued indices before resolving the names.

After 30 seconds and successful worker output, Tono retains both cores. Settings writes wait for playback to stop. For the first boot, leave the unit idle for 35 seconds with no buttons held. The song format and slot locations are unchanged.
