# Tono song starters and listening review

## Listening review for Tono sound changes

For factory songs, patches, sample loops, effects or audible generator changes, render representative WAVs from the actual playback path. Run `python3 firmware/tools/judge_audio.py candidate.wav --reference baseline.wav` with `GEMINI_API_KEY` supplied privately via the environment. Use a previous render with the same notes, seed and levels to isolate a change, or Garden when it is the musical reference. Use `--start`, `--seconds` and `--focus` to check a specific passage. Include a later passage when judging repetition or evolution. Judge the musical feeling and how it develops. For patch decisions, also render the individual sounds and ask about tone, attack, sustain and release. Match notes and levels when comparing two versions of the same patch.

Save the report alongside the test evidence. Attribute listening observations to Gemini, check its timestamped claims against the renders, and treat its suggestions as experiments. Keep the owner's listening feedback and existing DSP tests in the loop. If credentials, model access or audio are unavailable, report the listening review as pending. Only submit owner-authorized recordings to Google. Keep keys in the environment or an owner-authorized local `.env` outside version control. Exclude it from evidence and release archives.

## Creating Tono song starters

1. Define the feel, what leads, what answers, and what holds the piece together. Translate references into musical choices such as a continuous pulse, a slow filter sweep, a beatless bed or a changing piano register. Give the layers distinct jobs. One instrument can carry a whole piece across several registers. Prefer existing shared-engine patches, effects and generator policies, with song-specific voicing and mix settings before changing a shared patch.
2. Use the real factory preset and actual mixer to check the result. Render two seeds and compare sounding pitches and entrances. Verify all intended layers start, the manual note slots are empty, and the output does not clip. For continuous pieces, measure the longest gap between note onsets and also listen to whether releases and room tails bridge those gaps. Use a neutral performance state so Auto Travel cannot disguise the starter's own arc.
3. Review the mix and all active layers. Give Gemini an opening, a later passage and an alternate seed for mix judgments. For isolated layers, send short active passages with neutral labels so it can assess tone and each sound's role before seeing the patch names. Judge the shared effects and the interaction between layers in the mix. A quiet support layer can work in the mix even if its solo is uneventful. When softening a lead, check that it remains easy to hear in the full mix at matched playback level. An isolated layer can sound smoother at the same level while losing the harmonics that help it stand out. For a song verdict, include the longest quiet passage with its lead-in and return, and the most exposed bright attacks. Keep one listening gain for all windows of a mix. On revisions, blind the versions, allow “neither,” and require timestamped criticism of the preferred version too. Ask whether a listener can follow a phrase across the quietest passage and whether repeated accents become tiring. If the owner reports a problem the judge missed, use their observation to choose challenging excerpts and treat the earlier approval as superseded. Also audition the factory song via HOME → PRESETS → REC → PLAY in the exact package. A USER-slot render repeats its seed, while a factory recall generates a fresh take. Include a measured Auto Travel handoff if the song opens with Auto enabled, and check the actual patches before and after it.
4. Change one audible idea at a time. For timbre and mix comparisons, freeze the seed and event trace, match loudness, and use neutral labels in both an opening and a later passage. For generator changes, hold the sound settings steady and compare the resulting event traces and audio. Keep the earlier revision if the A/B shows no useful improvement. Follow the owner's per-song revision cap, with ten as the default. Stop when the brief and the mix verdict agree, and keep any residual layer-level suggestions in the notes. Retry transient API failures with bounded delays and report pending judgments.
5. Write the two-line PRESETS description from the accepted mix using the guidance below.
6. Keep the selected WAV, second seed, isolated sounds, judgment and event evidence with the source revision. Give the owner the full paths. Re-render the accepted seeds from the final factory source and compare the audio byte for byte before packaging.

Evening Array improved when the running pulse stayed clear through the strings. Fumarole found its identity through a resonant lead, a suspended bed and water-like air, with echo supplying movement. Window Light used seed-driven register, touch and slight timing differences to make four layers of one piano sound like a single evolving performance.

Last Tram is the reference workflow. It started with a tenor sax and a sparse Kawai Grand answering over a low pedal and tape noise. The early sax patch read as an organ and the piano as a celesta. A real tenor take with played vibrato, quicker attacks, the recorded piano decay and a lower piano register restored more of each instrument’s character. A loudness-matched, same-seed comparison then favored a wetter sax send. It gave the pauses a tail and left space for the piano. Gemini still wanted to keep listening when it heard an early and a late passage from the three-minute take.

## Writing the PRESETS description

Help a player decide what to recall while the current song plays. Listen for one gesture that distinguishes this piece from its neighbors. Name the sound, then say what it does or how another part answers it. Use a familiar instrument name if it helps someone imagine the sound. An internal patch code belongs in the score or listening notes.

For Copper Dial, the Wurli plays a clipped figure and the dub bass answers in its gaps. Its two LCD lines read:

```text
Dub bass slips into the gaps
in a clipped Wurli riff
```

Enter the copy in the factory song’s `AMB_SONG` entry in `firmware/src/amb_native.c`. Read both lines aloud as one thought and break at a natural pause. Compare with the adjacent songs and with the factory take, including any variation between seeds. Open HOME → PRESETS in the emulator and check both lines fit at the native font size. For a wording-only revision, the existing listening take and this screen check are sufficient.

## Updating the factory bank

After editing factory scores or patch defaults, generate the build headers in `build/gen`, then run `python3 tools/pack_factory.py` and commit the generated `firmware/src/amb_factory_data.h`. The packer builds both the C recipes and the device decoder and compares the staged songs, controls and lyrics byte for byte. `python3 tools/pack_factory.py --check` repeats the comparison without changing the file. The packed table covers only factory songs. User slots retain their own format.
