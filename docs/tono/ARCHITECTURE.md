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

An automatic one-core lock can survive firmware updates. On a clean boot Tono recognises the exact saved dual-core USB update fault from 0.99.5-opt in `cpu_safe.c`. If a one-core playback watchdog replaced the log, both consecutive settings records must pass their CRCs, the previous one must carry the exact USB fault and only the log may differ. A manual one-core choice, REC at startup, another fault or a failed boot guard prevents this exception. Before attempting the worker, Tono writes and verifies a one-core fallback in the existing settings journal. TRIED with WAIT=3 marks the attempt as spent. Interrupted trials stay on one core.

After 30 seconds and successful worker output, Tono retains both cores. Settings writes wait for playback to stop. For the first boot, leave the unit idle for 35 seconds with no buttons held. The song format and slot locations are unchanged.
