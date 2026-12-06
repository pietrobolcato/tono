# Try or install Tono

## Browser emulator

[Open the Tono player](https://pietrobolcato.github.io/tono/), click **Start**, then click **PLAY** for Garden. The browser runs the current stable firmware through [fm1-emu](https://github.com/joakimeriksson/fm1-emu). Use Big screen to show a larger view of the firmware display above the playable panel.

## macOS emulator

Download and extract the macOS ARM64 bundle from [Releases](https://github.com/pietrobolcato/tono/releases). From the extracted folder, run `./launch-emulator.sh`. The bundle runs the exact released firmware at 240 MHz with an emulated UC25HQ80. Saved emulator state stays on your computer. The launcher opens the emulator with physical MIDI disabled.

## M-VAVE FM-1

Download the firmware and release notes. Make a current whole-flash backup with FM-SWITCH, keep a separate copy and export any recordings you need. Verify the tool detects your flash variant and that you have a recovery route.

Import the versioned `.fwsc` into [FM-SWITCH](https://fm-1.drewr.dev/fm-switch/). Keep **Start the new firmware fresh** unchecked when retaining saved songs or settings. Review the write plan before confirming. Release v0.74.2-opt reports product `FM-1_900`. Starting with v0.74.3-opt, Tono reports `FM-1_967`. Match the product to the release notes and expect application writes within `0x04000–0x92FFF`. Sector count depends on the starting image. Stop if the identity or write area differs.

Keep USB and power connected through verification. After restart, check the version subtitle, play at low volume and recall a saved slot. A stock M-VAVE bootloader can require a USB_KEY if an application fails to start. See the [owner-run release check](../../.agents/skills/fm1-release-gate/SKILL.md) for backup and recovery details.

## USB backup and editing

Use a whole-flash FM-SWITCH backup to capture Tono’s saved songs and recorded takes stored with them. The JIANT object archive uses a different song format. Tono 0.97-opt retains its archive transfers, device identification and preference commands. A legacy restore skips empty entries that overlap saved Tono songs and refuses a conflicting write. Edit Tono songs, patches and steps on the FM-1.
