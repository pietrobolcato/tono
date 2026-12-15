# Tono native firmware

[Controls](CONTROLS.md) · [On-device Help](../docs/tono/HELP.md) · [Architecture](../docs/tono/ARCHITECTURE.md) · [Factory songs](../docs/tono/SONG_STARTERS.md)

## Build and test

The `ambplus/` scripts, build flag, save record format and package identity retain their established names for compatibility.

After [setting up the toolchain](../docs/tono/BUILD.md), run these commands from the repository root.

```sh
./ambplus/build.sh
./ambplus/test.sh
./ambplus/launch-emulator.sh build/felucca.fwsc
```

All scripts above operate locally. The emulator launch disables host MIDI inputs and does not enable its USB bridge.

The scripts look for their dependencies in `../dependencies/`: the pinned JieLi compiler, AC79 SDK, Python environment and official fm1-emu v0.5.1 binary. `ambplus/build.sh` supplies those paths and pins the Docker image by digest. Override PYTHON, JIELI_TOOLCHAIN, AC79_SDK or AMB_EMULATOR for another location. For exact versions, check the `SOURCES_LOCK.json` delivered with each release.

Tono uses the JIANT update loader and package format. The application stores its initial RAM code and data as lossless compressed blocks. At startup it expands the blocks into their linked addresses before starting audio. The ELF retains the original sections for debugging. To check the boot decoder against those sections after a build, run `python3 tests/tono_boot_payload_test.py build`.

The default `./build.sh` with AMBPLUS unset still builds upstream JIANT. This keeps the original regression/golden baseline available. For the complete upstream suite, build with `AMBPLUS=0`, then run `tests/run_tests.sh` with the SDK and Python dependencies available. Keep separate build outputs for Tono and JIANT.

The targeted Tono tests exercise real C DSP and bitmap rendering against hardware stubs. The hardware emulator executes the actual pi32v2 firmware package, including flash command support, DMA, interrupts and the native LCD. To capture the settled splash, run `fm1-live --fwsc /absolute/path/to/felucca.fwsc --midi none --shot 1400 --lcd-only` in an empty working directory. The capture is written to `work/lcd.ppm`.

## Song storage

Tono has 32 song slots. Each uses the existing pair of 4096-byte sectors with up to 3840 bytes per record. Slots 1–4 use the project objects at 0x97000–0x9EFFF. Slots 5–32 use the 28 song objects at 0xA0000–0xD7FFF. The original eight addresses, object IDs, version 5 format and recovery scheme are unchanged. The JIANT song index begins at 0xD8000 and is outside this range. The four Generate recipes remain separate.

A live capture waits until playback stops to write. Existing JIANT records in these pairs appear as UNREADABLE and require explicit replacement. Make a whole-flash backup before switching firmware. Earlier eight-slot Tono builds only browse the first eight songs.

See the [installation and recovery guide](../docs/tono/INSTALL.md) before changing firmware.

## Sources and history

Tono uses JIANT’s hardware and audio code. The AMB-1 Euclidean and voice-leading helpers in `firmware/src/amb_harmony.h`, the Garden conductor, Sine FM and Soft Pulse voices, and shared space effects retain their MPL-2.0 notices. See [licensing and credits](../LICENSING.md).

The [changelog](../CHANGELOG.md) covers public Tono releases. The [development archive](archive/) holds the early AMB+ and Garden design notes and test reports. Those reports describe their own builds. Their local recordings and test packages are outside this repository.
