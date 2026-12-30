# Tono control card

## AMBO Pad and Drone sounds

On a Pad or Drone layer, open **EDIT → SOUND**, turn ALGORITHM to an **AMBO** sound and press REC. The preview describes the proposed sound as you browse. COLOR tilts the spectrum, MOTION sets the depth of the swells, DETUNE changes the beating and AIR adds noise. EDIT opens LOW, MID, HIGH and RATE.

Each AMBO sound can play up to four notes within the shared voice budget. A full-detail sound played on its own uses up to 64 moving harmonics, and a compact sound uses up to 32. Extra notes use the strongest 20 harmonics, or eight if the CPU is already busy when they start. Under load, a full-detail lead in an ensemble eases down to its strongest 32 harmonics and opens up again when it plays alone. Four compact layers can each play their own lead. Auto keeps the composition’s rhythm and rests.

**Browsing sounds and songs.** On EDIT → SOUND, turn ALGORITHM to move through the selected role’s sounds. The accent label names the proposed sound’s group. On Pad, Uta Choir, Veiled Mezzo and Open Aria are together under VOICE. Auto is the last sound choice. From HOME, turn PRESETS through AMBIENT, ACOUSTIC, PULSE, CINEMATIC, SOLAR, DREAM, AMBO, VOICE and occupied SAVED slots. Turn SELECT in either picker to preview the first item of the next or previous group. In SAVED it lands on the lowest occupied, readable slot. On HOME, turn PRESETS to open the song picker first. REC applies the sound or recalls the song using the displayed handoff. HOME cancels the preview.

**SOLAR and DREAM factory songs.** From Garden on HOME, turn PRESETS one click clockwise, then turn SELECT three clicks clockwise to **The Blue Hour**. Use PRESETS to browse 13 songs in SOLAR or turn SELECT one more click to find 5 songs in DREAM. REC recalls the displayed song and HOME cancels. Each song has four editable Pad layers with written patterns. They begin with the written score. With Auto on, Written defaults to Evolve in these two banks, so free parts can later join Counterpoint. To hear the original arrangement throughout, turn K4 off on GLO → Compass before PLAY. To keep the notes while the mix evolves, choose EDIT → Handoffs → Written Keep. To change one, select that layer and open EDIT → PATTERN. EDIT opens Evolve melody. SEQ switches to Auto. The earlier Solar A and Solar B pair stays together in CINEMATIC.

**AMBO factory songs.** From HOME, turn PRESETS through the groups. PULSE includes The Blue Platform, Copper Dial and Last Bus East. VOICE includes Ame no Oto and Yoru ga Akeru. AMBO includes Lamps on the Water, Rain on Glass and Low Tide Glass. Press REC to recall and PLAY to start. These eight songs start from their listening takes’ seeds. The Blue Platform, Ame no Oto and Copper Dial start with a manual melody on layer 1. Yoru ga Akeru has one on layer 4. Each opens in Drift at one note every two loops. In Rain on Glass, RAIN drifts every 16 loops and PRIS every four, while H174 and DEEP play in Auto. In Low Tide Glass, all four parts drift within D minor pentatonic. Adjust Drift under EDIT → PATTERN → Evolve. On the Uta Choir layer of Ame no Oto or Yoru ga Akeru, open EDIT → SOUND → EDIT to read or change the sung phrase. Edits can be saved to a user slot.

KODA, A432, H639, H963, OMNS, JAHO and KAZE bring out the played pitch or one of its octaves as their overtones move. A432 carries a bass octave. Pad and Drone share the same sound bank. Selecting a different sound within a layer role keeps its manual melody, Drift progress and manual arpeggio settings.

The AMBO bank includes PRIS, ZERO, PLNT, RAIN, DEEP, LAMP, KODA, LEFT, A432, H174, H639, H741, H963, OMNS, JAHO and KAZE. Older sample slots recall Kawai Grand for Soft Chime, Lower Choir for Tape Vowel, Ocean Drum for Kiel Harbour and Radio Check for the retired speech clips.

When you recall an earlier AMBO trial song, its retired AMBO patches play PRIS. The stored song changes only when you save it.



The playable instrument is the real `.fwsc` package in Joakim Eriksson's FM1 hardware emulator. The handoff HTML is a visual specification. Use one sounding instance at low volume; preserve unsaved emulator work before switching packages.

## Interaction pattern for new features

Start with the action a musician wants to take during a performance. Find a shipping page with the same action and reuse its navigation, button roles, four physical knob positions, typography, spacing, selection highlight and footer components. An unused knob keeps its column. Give every assigned knob a visible label and value.

Keep browsing and playback independent. A live viewer follows the current item, lets SELECT inspect its neighbors, and makes the route back to following clear. Preserve the player’s work when changing an independent setting, such as pronunciation. For a staged edit, identify Current and Proposed, offer REC Apply and HOME Cancel while the draft differs, then make the applied result visible. Reserve SAVE for persistence.

Keep button and encoder instructions in the footer. The body shows musical values, choices, and status. The dedicated Help screen explains controls in detail. Group shortcuts by task on titled pages. Introduce each role separately and start with the active role. Keep ranges and choices directly below their explanations. Separate the Help header and navigation from the body with dividers.

Proposals own the display above the navigation footer. Show the proposed result there and hide the underlying page’s controls. HOME + ALGORITHM shows only the two actions for the selected layer. Turn ALGORITHM to keep its type and change its sound, or to change its type. REC triggers the Auto choice, at the next bar during playback.

On every screen with a footer, lay out shortcuts from left to right in reading order. Fill the first line with as many complete commands as fit, then continue on the second. Keep each control, button combination and action label together. Count the cap padding and middle dot when measuring the available space. SEL changes the main page. SELECT moves within a page. HOME + EDIT opens contextual Help, SELECT browses the shortcut guide and each assigned knob, and HOME closes it.

- **EDIT opens detail in place.** Keep the familiar controls on the main page. Name the detail action in the footer, use EDIT to return, and explain each changed knob in HOME + EDIT. For a bounded range, show units, let either endpoint meet the other, and clamp the endpoint being turned.
- **SELECT navigates** the current screen, such as a layer, module, detail group or LFO category. **Turning ALGORITHM on HOME opens Compass**. On the relevant editing pages **ALGORITHM proposes a replacement** chord, role, patch or sample source. Continue turning ALGORITHM to browse. Describe proposed sounds by what someone would hear, using auditioned descriptions for factory sounds.
- **PRESETS belongs to the current page.** HOME offers songs. SOUND offers three variations of the selected patch. ADSR envelope, LFO, each layer and master FX module, and both EQ pages have local settings. Pages without a bank ignore PRESETS. A local preset changes only its page's settings. LFO presets keep the destination.

On HOME, PRESETS opens the song picker. From Garden, one click clockwise previews Last Tram. The group name and two lines of copy describe the proposal. SELECT skips to a group’s first song. The last two CINEMATIC songs are **Solar A** and **Solar B**. A opens with a round sub, brass and rising strings. B brings lower and upper choirs forward over the same bass and pad. With A playing, turn PRESETS one click right, choose By layer and 8 bars, then press REC. Turn one click left from B to bring the strings back. Any saved user slots follow the factory songs.
- **REC commits, HOME cancels.** Browsing a proposed change is silent. Numbered knobs are direct performance or parameter edits. Retain dedicated actions such as REC for pattern entry and SAVE for storage. Add contextual help, a pending REC light, and tests for browsing, cancellation and commit with each new proposal.

- **HOME → SELECT** cycles through MASTER and L1–L4. Highlight **MASTER** for the whole mix. With a layer selected the MASTER knob adjusts just that layer. In EDIT it adjusts the layer being edited. A layer change shows its level at the top of HOME for 1.2 seconds. The highlight tells you which control is active when the mix readout returns.
- **Headphones.** Turn MASTER fully left before power-up. The opening sound and the first song start at the knob position or 15%, whichever is lower. With MASTER selected, turn it slowly clockwise to set the listening level. Turning fully left mutes the mix even after a layer edit. Hold HOME to reposition the knob without changing gain. If the knob is already high, turn it down and back up to use the full range.
- **Recall.** A louder saved master cannot raise the mix above the listening level you set. Quieter songs can still fade down. Only turning MASTER for the whole mix can raise the limit. The limit resets at power-up. The startup cap leaves saved song levels intact. As before, an explicit mix edit is included when you SAVE.
- HOME / Master K2 controls **Density**. At 100% the song plays as authored. Turning down skips more sequencer attacks across layers. At 0% no new sequenced attacks start. The clock, live keys and release tails continue. Hold HOME and turn K2 for the original Echo macro. Density saves with the song. To reopen a save on 0.54 or earlier, save a copy at 100% density.
- HOME knobs: displayed performance macros, bounded offsets from deep baselines. Pad/Drone knob 3 is SUSTAIN, affecting envelope, hold length and generated activity. New factory Pad/Drone patches have sustained envelopes and 84% base activity. Existing user envelopes are retained.
- HOME shows battery bars and a lightning bolt beside them when it detects an active USB host. The bolt is an external-power indicator.
- HOME keyboard: shared pitch-class pool. Bright keys are chord tones, softer lights are available pool notes. Tap to add/remove classes for generation; tonic stays and at least three classes remain. A stock scale replaces the custom pool; key transposes it. EDIT's keyboard can otherwise audition literal/off-scale notes, except on PATTERN or while its sound is being replaced.
- EDIT opens the selected layer (MASTER opens GLO MASTER FX). Seven pages: MODE, SOUND, ENVELOPE, LFO, PATTERN, FX, LAYER EQ. Physical **SCL** is the handoff's **SEL** page button.
- MODE ALGORITHM previews a layer type. REC commits the same type change as Auto Travel and HOME layer evolution. The incoming layer starts on AUTO in its patch register and keeps its mix level. A new role or sound starts with its patch sends, default HOME macros, 100% HOME density, flat layer EQ, dry grain mix, and layer filter off. Sound-only changes keep the existing sequence. Turning ALGORITHM alone is silent. EDIT opens SOUND. HOME + SAVE on MODE proposes restoring this track to its last loaded sound, macros, pattern, level and layer EQ; REC confirms, HOME cancels. Other layers and global settings remain.
- **LFO** opens the layer’s LFO page. Press **LFO** again to switch between LFO 1 and LFO 2. Both have the same controls. Turn K3 DEPTH down to Off to disable the selected LFO. **EDIT** opens its Rate settings. K1 selects Fixed, Rnd Hz or Rnd Bars. Fixed gives K2 its usual Hz and tempo divisions. In either random mode K2 sets the minimum and K3 the maximum. Bars are whole four-beat bars, 1–16, initially 1–4. Each cycle picks a duration and follows tempo changes while it runs. EDIT returns to the waveform page, where K2 shows the live rate or bar count and shifts both limits together. Shape, depth, SELECT category, K4 destination and LFO presets belong to the waveform page. Rate ranges are song settings. For recall on firmware through 0.53, save a separate copy with all layers set to Fixed. The 0.54-dev preview also requires changing Rnd Bars before recall.
- On SOUND / PATCH, ALGORITHM proposes a patch. The proposal shows the current and proposed names and a listening description of the destination factory patch. Auto is the last choice. It compares sounds from the role’s Travel palette against the other audible layers. REC takes the exact suggestion on screen. For Sample, Auto picks a factory recording. A personal take has no factory description. REC applies the patch with the usual release tail. HOME cancels. EDIT toggles PATCH/DETAIL; DETAIL SELECT cycles ENGINE/FILTER/PLAY. Ordinary parameter knobs remain direct. On SAMPLE / SOURCE, ALGORITHM proposes and REC applies a PCM source. EDIT opens Playback, SELECT switches Playback / Character, and EDIT returns to Source. MIC TAKE enables USB capture.
- Patch, sample-source, role and restore replacements use **GLO / COMPASS / EDIT / Handoffs / K1 TAIL TIME**, 250–30000 ms in 250 ms steps. Fresh factory arrangements use 9000 ms. Current amplitude falls smoothly; FM6 internal envelopes are held while oscillators continue. In RELEASE mode the incoming patch enters after the outgoing envelope finishes. In CROSSFADE mode it can enter while the release is still audible. Already-ended hits/one-shots cannot be stretched from silence. Rapid choices coalesce without restarting the old release. Pending state is shown in the footer; edits to the queued sound apply on arrival. Realtime overload protection can override tails under stress.
- During **Recall** with **Crossfade**, the outgoing and incoming layers overlap where voices are available. The master follows the new song’s level up to the listening limit over the outgoing tail. Turn MASTER to take over from the level you hear. With **Release**, the old mix, EQ and FX stay in place until the tails finish. Both modes share one reverb, which can reset when the song changes its model.
- The former global GLIDE shortcut is now TAIL TIME; individual GLIDE remains in SOUND/DETAIL/PLAY. Normal AUTO chords and key/scale/pool edits keep their normal note envelopes/common-tone holds. Queued GENERATE styles apply to upcoming notes at the four-bar boundary. Held notes finish their gates and envelopes, and manual patterns keep their notes and timing. No generator-imposed pitch slide or automatic per-chord volume fader is added.
- GLO DRIFT ALGORITHM proposes a compatible chord degree. REC commits immediately while stopped or at the next bar during PLAY. It does not change tonic/key. DRIFT SELECT chooses OFF/1/2/4/8/16/32/64 automatic bars. The seeded degree bag avoids immediate/A–B–A repeats; eight PHRASES also vary Pad motifs and six voicing pairs.
- GLO GENERATE knobs 1–3 choose 9 rhythms, 13 phrases and 7 interplay policies after a 90 ms pause. Knob 4 sets variation. During PLAY, style changes share the next four-bar mark. Choosing the active style cancels its pending change. PRESETS browses six factory setups and four user slots. REC applies and HOME cancels. A direct Generate edit supersedes a queued preset. Only the Counterpoint Auto preset switches eligible written parts to Auto and enables Travel Auto.
- LFO dot follows the real DSP phase, at the chosen frequency/shape; S&H uses its actual held value. Fast oscillation is sampled at display refresh. Send and routing diagrams show their settings. SOUND → EDIT → Filter displays the live synth spectrum, with low frequencies on the left and high frequencies on the right. The filter curve shows the response around the selected cutoff. On the synth and layer FX filter, K4 selects 6, 12, 18 or 24 dB/oct for low-pass and high-pass. A steeper slope removes more sound beyond the cutoff. For Bell and Band-pass, K4 sets the width around the centre frequency. Band-pass attenuates frequencies on both sides. K3 selects its slope in 6 dB/oct steps.
- In an automatic pitched layer, open **SEQ → Pattern** and set **MODE** to **Arp**. **SPEED** sets the steady pulse. **ORDER** selects Up, Down, Up/Down, As played, Down/Up or Random. **RANGE** spreads the figure over one to three octaves. In **Song**, the pitch display and sounding notes follow each chord change.
- Press **EDIT** on that page to open **Arp settings**. **SOURCE** selects Song, Held or Latch. Play the keys on the Arp page or its settings page. Held uses the keys under your fingers. Latch lets you lift your hand and keeps playing until you play the next chord. **TIMING** selects the steady pulse or the layer’s generated rhythm. With Layer timing, each hit advances the figure. **GATE** sets note length from 10% to 100%. Knob 4 sets **ORDER** here too. Press **EDIT** to return or **SEQ** to switch to your manual pattern.
- To hear the two timing modes, recall **Glass Landing** for a steady two-octave harp, or **Night Bus** for a descending bass on rhythm hits. In HOME → PRESETS, Glass Landing is under ACOUSTIC and Night Bus is under PULSE.
- On pitched layers, PATTERN REC captures the generated 16-step phrase and arms silent entry. Use SELECT to choose a step and press any white or black key to write its pitch there. The cursor stays on that step. The keyboard softly lights in-scale pitches and highlights the note at the cursor. Knobs 3 and 4 edit pitch and velocity. ARP clears the selected step. On Drums, SELECT chooses a lane and the 16 white keys toggle its steps directly. Keys write silently, including during playback. REC ends entry and preserves the manual pattern.
- Pitched patterns show a letter above each sounding step. PLAY and EDIT include the octave. K3 NOTE shows the selected manual pitch, such as C#6, or REST for an empty step. C4 is middle C. Drums keep the selected lane and on/off steps.
- PATTERN's **amber marker / PLAY number** is the actual layer step, respecting SPEED and swing dispatch, including rests. It is a clock position, not a note-on/audio-level meter; envelopes and echoes sound between steps. The **thin green marker / EDIT number** is the selected entry slot. The page updates at up to 20 Hz. Press SEQ again to toggle MANUAL/AUTO and keep your manual steps. On a manual pitched layer, EDIT opens Evolve melody. REC from AUTO captures a fresh phrase.
- The master peak limiter runs automatically on the stereo mix during play, including patch handoffs. A peak on either side turns down both channels together. Gain returns gradually as the peak passes. Master EQ and its output trim follow the limiter.
- Turn SELECT in layer FX to EQ, or press SCL once after FX. In GLO, press FX to open Master FX and turn SELECT to EQ. Both EQs use K1 for Type and K2–K4 for Low, Mid and High. Each band covers −24 to +18 dB in 0.5 dB steps. Isolator silences a band at its minimum. Each layer shapes its own dry signal and effects sends. Master EQ shapes the stereo mix.
- Texture: fresh patches use sustained NOISE, 100% activity and AUTO STEADY mode, which holds a continuous voice regardless of sparse conductor events. PULSE/DRIFT/BURSTS/SPARSE modes allow gated texture activity. Sound changes reset fresh Texture recipes to STEADY. High Air and Distant Hiss replace the pitched Glass Wind/Distant Voices factory recipes. Saved old PHASE patches retain their original names/parameters; choose a fresh Texture patch for the revised palette.
- HOME PRESETS browses the factory bank followed by recallable user slots. After a confirmed choice the knob continues from that position. K1 **HANDOFF** selects **Recall**, **By layer** or **Thin & build**. For the two gradual modes, K2 **LENGTH** selects 4, 8, 16 or 32 bars, initially 8. Press REC to start on the next downbeat during playback. Press HOME before that downbeat to cancel. With transport stopped, REC loads the song immediately.

  **Recall** brings in the whole destination together. **By layer** changes one layer per quarter of the chosen length. With eight bars, the new sounds and their parts arrive on bars 1, 3, 5 and 7. The outgoing bass, pad and drone tend to stay later when other roles are available. **Thin & build** spaces out attacks, introduces the destination groove around the midpoint, then brings back the full pattern. Both gradual modes ease the shared mix and tempo toward the destination. Harmony and effect models change midway. The last bar already plays at the destination level and tempo. Pressing STOP during the handoff completes the recall. The destination slot keeps its stored notes and settings.
- SAVE: SELECT chooses a destination. SAVED slots can be recalled, EMPTY slots are free, and UNREADABLE slots need explicit overwrite. REC captures the current piece. During playback the snapshot waits in RAM and writes automatically on STOP. Wait for SONG SAVED before closing the emulator or powering down. A second REC confirms overwriting an occupied slot. Failed writes retain the previous CRC-verified A/B copy. Unsupported flash is refused.
- On HOME, select a layer and hold HOME while tapping PLAY to lock or unlock its sound. A padlock marks locked layers. Travel skips the layer’s patch, role and sound macros. Its notes keep playing and you can edit the sound yourself. Saving the song remembers the locks. After unlocking, the next eligible Travel move can change the sound.
- HOME held + SELECT in EDIT changes the edited layer on the same page; the volume target stays at the last HOME choice. HOME + OCT− toggles mute for the current layer (the edited layer in EDIT); HOME + OCT+ solos/unsolos it.
- Emulator combinations: hold either computer **Shift** and press **Z** (or click OCT−) to toggle the current layer’s mute. For other combinations hold computer **7** (HOME), then **Z** (OCT−) / **X** (OCT+), or click the corresponding panel button while holding 7. Hold 7 plus left/right for cross-layer editing. The mouse alone holds one control at a time.
- PLAY tap starts/stops; hold 800 ms for emergency output fade. A later tap reopens the output. ENV/LFO/FX/SEQ/ARP are layer shortcuts; During PLAY, OCT± queues a lasting octave shift at the next downbeat for the selected layer (all four at Master). The shift stays through later bars and STOP/PLAY. Each tap moves one octave, up to ±3 per layer. Tap the opposite direction to move back. Q+1 means one octave up is queued, O+1 means active. On HOME and ENSEMBLE you can queue the first bar before PLAY. In a stopped editor OCT± shifts the audition keyboard. LEDs indicate available actions; pending REC confirmations breathe, recording REC stays solid.
- The footer shows active navigation shortcuts and HOME + EDIT for Help. It uses the theme accent when you use a visible control. Transient notices can overlay the footer. Fullscreen Zen keeps its wordmark-only layout.

## Auto and Compass

Press **GLO** for **Compass** on the JOURNEY screen. Press PLAY to hear the song. Opening the map leaves Auto and playback alone. K4 shows whether Auto is on.

The **session timer** at the top of Compass starts with PLAY, even when you are on a different screen or Auto is off. It counts minutes and seconds and adds hours after 59:59. Stop briefly to save and the timer holds its reading. Restart within five seconds to include the gap. After five seconds stopped, the final time stays visible until the next PLAY starts at zero.

**Past, Now, Next** identify the three sets of points. When the route changes, the dots glide into place over 0.8 seconds. This movement has no effect on the notes or jump timing.

The white marker shows the music now. Blue points and a solid line trace up to four moves you heard. Hollow gold points and a dotted line show the next four moves. The top corners read **Dark & busy** and **Bright & busy**. The bottom corners read **Dark & still** and **Bright & still**. Left to right combines the mix colour with the chord quality. Height follows the energy of the passage and whether parts lead, answer, gather or rest. Close points spread apart for readability. Each step represents one decision, even when the time between decisions varies.

| Control | What you hear |
|---|---|
| K1 Pace | Slow waits 16–32 bars between decisions, Steady 8–16, Moving 4–8 and Fast 2–4. Instrument changes usually take several decisions. EDIT lets you set a custom interval. |
| K2 Change | Subtle moves colour and harmony. Gentle adds occasional new sounds. Wide lets the journey change patterns and roles too. Endless builds to busier passages and lets the music thin out again. |
| K3 Memory | Higher values favour earlier phrases and instruments. Zero skips automatic recollections. The percentage sets the strength of this preference. |
| K4 Auto | Off pauses the journey while the song plays. On starts a fresh wait. On HOME you can also hold HOME and tap GLO. |

K1 and **EDIT → Movement** share one timer. Pick a Pace to set both limits. A different interval or unit shows **Custom** on K1. Turning K1 again replaces those limits with a preset. Movement shows the remaining wait and the range.

At 100% Memory, once a phrase is available, Auto leaves at least two moves between revisits and gives each eligible move about a one-in-three chance. At 55% that chance is 18%. A return can put a familiar line in another part. The archive holds up to eight short fragments during the performance.

Turn **SELECT** or **ALGORITHM** on Compass. Turn left for the past or right for the future. The orange diamond marks your choice. The top row shows the offset, mood and chord. **Playing** shows what you hear now. **Jump to** describes the destination. The music continues while Auto holds the next decision. Turn back to NOW or press **HOME** to cancel.

Press **REC** to jump on the next bar, or immediately when stopped. This works with Auto off. A forward jump takes the selected mood and chord in one move. The dotted route comes from the Journey planner. Drift, new phrases and edits can change upcoming decisions before you start browsing. The ensemble chooses playable parts at the destination. Going back recalls the previous generator choices, a phrase when available and eligible instrument identities through normal handoffs. Edits and locks take priority. Your mix, LFO routes and written notes stay yours. The performance continues from there. A newly loaded song starts a fresh history.

Press **SEL** once after GLO for **Drift**. SELECT spaces extra chord checks from 1 to 64 bars or turns those checks off. K1 Harmony sets their chance. Garden scales a time window instead and shows its approximate duration in seconds. Auto can still change harmony when it makes a move. K2 Timbre, K3 Rhythm and K4 FX vary the tone, note density and room send between moves. Turn ALGORITHM here to compare chords. REC applies and HOME cancels.

Factory songs start with **Fast / Endless / 85% / On**. Auto makes a decision every 2–4 bars. Memory gives each eligible move a 28% chance of a return. Try **Steady** for a longer wait. On **Ochre**, listen for the parts trading phrases before a new instrument arrives.

**EDIT → SELECT one click → Handoffs** starts at **9 s / Crossfade / Evolve / Auto FX On** on factory songs. Saved songs recall their own settings. Turning Auto off and back on keeps your edits.

On HOME, turn **ALGORITHM** to browse the same route. SELECT also moves the diamond once the map is open. For a single layer, select it on HOME first, then **hold HOME while turning ALGORITHM**.

**Explore** lets you aim anywhere on the same Compass. ALGORITHM alone selects one of the blue past or gold future points. From HOME with Master selected or from GLO → Journey, hold **HOME** and turn **ALGORITHM**, then release HOME. The first turn opens Explore at the bright **Now** star. Turn **K1 Colour** left for darker harmony and tone or right for brighter. Turn **K2 Activity** left for more space or right for busier phrases. The captions describe the destination as you turn the knobs. Colour ranges from **Mellow lows** to **Airy highs**, and Activity from **Long rests** to **Shorter rests**. The star follows the live music on both screens. The orange diamond marks your free destination. The moving dashes connect it to the star. The blue and gold route stays visible. Auto keeps playing as you aim.

Press **REC** to start on the next bar. The star takes one to five bars to arrive, depending on distance. When stopped, REC applies the move immediately. **HOME** cancels before the downbeat. Once the move starts, HOME exits the view and the music keeps moving. **GLO** returns to Journey. Explore keeps your tempo, key, scale and sound locks. It shapes the available parts, so a written pattern can keep its rhythm. Auto resumes from the new point if enabled. With Auto off, you choose when to move again.

On **Endless**, a swell and release span 12–18 Auto moves. Pace controls how long this takes. Listen for quicker answers, then a quieter pair of instruments in front while the backing rhythm leaves space. The foreground can change each time. A new Auto sound brings its own glide, except on bass. The original sound can still return. Use **Wide** to keep the layer’s glide as its sound changes.

With **Wide** or **Endless**, Auto can change an instrument’s role as well as its sound. It can trade a pitched part for Texture when a pad or drone and at least two pitched parts will remain audible. Texture can become a pitched part again. Bass, drums, manual parts, samples, sung lines and locked sounds keep their roles. After a manual instrument edit, Auto waits at least four decisions before a new patch and eight before a new role. Hold HOME and press PLAY on the selected layer to keep its sound locked.

Press **EDIT** on Compass and turn **SELECT** to switch between the two Timing pages. EDIT returns to Compass. SEL continues to Drift. Hold HOME and tap EDIT for the manual.

- **Movement** sets a custom interval in Bars (up to 512), Seconds, Minutes or Hours (up to 120). Set Min and Max equal for a fixed wait. With different limits Auto chooses a new wait in that range each time. The bar fills towards the next decision. The countdown shows the remaining wait rounded up in the selected unit. A decision can be a change of colour alone. Adjust Change with K2 on Compass.
- **Movement score** shows one row per layer, with Layer 1 at the top. Higher dots mean higher notes. Stars flash as each note plays at the white line. The notes to its left are the performance so far. The notes to its right are a forecast that can change as Auto moves.
- Dim outlines mark a phrase the players expect to repeat. A gold outline marks a played Coherence note. A gold line connects the two parts when both play that step together. A white outline marks a later return from Memory. Ordinary chords and drum hits can flash together without a link. The countdown below the score still shows when Auto will decide what to do next.
- **Movement K4 · Coherence** controls how often a short phrase comes back and how closely the parts play together. **Off** keeps the usual Auto behaviour. **Low** repeats a phrase twice. A second voice can join at the ending. **Mid** adds a third pass with the two parts together. **High** lets both parts share the line on the first three passes. On the fourth, the second part plays its own line and joins the ending. There is a short break before the next theme. Save the song to keep your setting.
- Coherence listens to notes as they play. It follows up to eight attacks in a busy riff, including the changing last notes of an acid bass line. On a slow tune it can wait up to three bars. For a fast line, a second part can leave out lighter notes. After two shared attacks the final three notes can enter Memory. **Compass K3 · Memory** governs later returns. Turning Memory down still lets the players repeat a line here and now.
- Leave Auto on and give at least one melodic part room to play. A fixed 16-step written tune at 1/16 can lead an Auto part without changing its own notes. The separate **Written** setting governs whether written parts eventually join Auto. Muted, locked and arpeggiated parts, dedicated vocals, drones, drums, textures, samples, explicit replies and Orchestra keep their own jobs. With Symbiosis Dialogue, Tono can repeat an incoming phrase after the guest finishes. It marks that phrase as borrowed so the two players do not pass it back and forth forever.
- **Handoffs** sets tail time, Crossfade or Release and how to treat written steps. Written **Keep** protects manual parts. **Evolve** lets eligible written parts join Counterpoint at a later scene. Manual arps and melodies already evolving stay under their own controls. Taking a part back to Manual in SEQ keeps it yours for this session.
- **Handoffs → K4 Auto FX** lets effects follow the music while Auto is running. The bottom row names the current effect. Turn it left or pause Auto to ease back to your own mix. The Drift settings and both of your LFOs still work with Auto FX off.

Try **Ochre** with its factory settings. Press **EDIT** on Compass and turn **SELECT** to **Handoffs**. Turn **K4** left and right to compare. Listen for a pulse in the held strings. On **Garden** try the same settings and listen for the bells to move in stereo. The order can change each time you press PLAY.

Auto FX takes its depth from the current energy, K2 Change and the FX amount on GLO → Drift. It can bring in a tremolo near the beat, send replies to delay, soften a dark passage with filter and EQ, or widen a quiet passage with pan and reverb. The extra movement recedes when a phrase returns. A separate slow LFO moves pan or filter without taking over either of your two LFO slots. Auto FX leaves bass, drums, personal samples, sung lines and locked sounds alone. SAVE keeps the switch and your own settings. The moving offsets start fresh on recall.

Sound locks, sung parts, personal samples and modulation tied to a particular engine can keep an instrument in place. Auto moves the four layer macros, master clip drive and delay tone.

With **Endless** and **Auto FX** on, a new instrument can shed some of the previous sound’s character. A fast filter wobble, pitched grains, a strong tremolo or a long echo can recede much more than gentle panning. Chorus, reverb, drive, the layer filter and EQ boosts can ease back too. Echoes already ringing keep their tails. The original treatment can come back when the original instrument returns on that layer. Another instrument playing the same phrase keeps its own balance.

The LFO page shows the live range. Edit an LFO or a layer effect to give it priority. The other LFO and effects can keep changing. Editing Glide also keeps your setting through automatic changes. Choosing a fresh sound or recalling a song clears temporary overrides. SAVE keeps your programmed values.

To keep a moment, choose **SAVE → an unused slot → REC**. Stop playback to finish a queued write. Recalling that song begins a fresh journey from the captured arrangement. The history of past phrases and the exact playback position start afresh.

At Wide and Endless the same journey chooses when to vary patterns, enter or leave Counterpoint and change a free instrument’s role. An arrangement can thin out without loading a break preset. Earlier saves keep their Auto switch and Movement interval. Separate pattern, layer type and break timers in old saves are ignored. Written parts in older saves start on Keep. Choose Evolve on Handoffs if you want them to join in.

## What follows a saved song

SAVE shows 32 song slots in four rows of eight. Turn SELECT to choose a destination. One step left from 1 wraps to 32. An icon or underline marks a used slot. The selected slot shows its draft name and icon in the title strip. K1 moves the underline through seven positions. K2 chooses a space, A–Z, 0–9 or a dash. K3 chooses Off or 48 icons in six groups of eight. The colours identify the groups in SAVE and the saved song preview. Layers are orange, music blue, sky pink, landscape gold, travel green and signs violet. The shade adapts to the background in each theme. Turn one click left from Off for a check mark. These labels leave the music unchanged. Changing slots discards unconfirmed edits.

Earlier icons keep their meanings. Older builds with only eight icons hide the entire label when they encounter a newer icon. Before going back to one of those builds, use Name only to choose Off or a layer symbol if you want to keep the name visible.

To label an existing song without replacing the music, turn K4 right to **Name only**, then press REC. The screen says RENAME. This preserves the stored song, including an embedded recording. With K4 set to **Song**, REC captures the current music and label. For an occupied or unreadable slot, press REC again to confirm replacement or HOME to cancel. Editing the draft disarms replacement. A QUEUED write completes on STOP, even if you leave SAVE. Wait for SONG SAVED or LABEL SAVED. Under HOME → PRESETS → SAVED, browse labels and press REC to recall. Empty and unreadable slots are skipped.

SAVE → choose USER 1–32 → REC captures the mix, master and layer gains, layer patches and parameters, EQ, effects, patterns, harmony, generator and Travel controls. It also captures each layer’s applied octave, mute, solo and sound locks, the Zen landscape choice, and FX bypass. During playback the selected recall mode starts at the next bar. SAVE while playing captures the settings at that moment and writes them when playback stops.

Theme applies across the instrument. Selecting a factory song loads its authored arrangement. To keep an edit to a factory song, save a user copy. Songs from earlier versions can be read, including embedded short takes. To use an older firmware again, retain the original backup, since the older reader lacks the new settings extension.

## Zen landscapes

Hold **HOME + ARP** to open Zen. Train Ride is the default. Saved songs recall their chosen view. **SEL (SCL)** cycles through Train Ride, Contour, Compass and Afterglow. Tap **HOME** to return. SELECT, MASTER, the four macros, ALGORITHM travel, PRESETS and transport retain their HOME actions. The control LEDs go dark. In Train Ride and Contour, the Tono wordmark stays white in Studio Dark and black in both light themes. HOME + EDIT opens contextual help. Real synth onsets and envelopes shape Contour. Train Ride keeps its terrain steady and moves from clear sky through overcast to rain. Travel changes palette, contour spacing, horizon height, relief and weather. The first PLAY after power-up gives Train Ride a fresh route for the session. It combines that timing with the song’s seed to place dunes, mountains, towns, quays, sea, woodland and viaducts along the track. At neutral Travel, clear skies predominate. Cloud banks drift across the sun before rain arrives. Nearby drops move faster and appear longer. In heavier rain you may see a distant lightning fork behind the hills. It is purely visual. Some overcast mountain stretches bring drifting snow. Playback starts just after high noon. The sun slowly descends as the train travels, setting before the moon rises on the opposite side. One day and night take 64 bars. Each night has a seeded phase and the halo follows the lit side. Dawn reverses the sequence. A low retaining wall rises beside the track into the first covered arch. Roughly seven tunnels in eight have open stone arches framing the moving landscape. The rest are enclosed. Warm wall lights pass before daylight rolls back into view. Neighbouring regions meet along the track. Cacti and scrub dot the sandy ridges. Look for solitary soaring birds over dunes and peaks, gulls around water, and smaller flapping birds inland. Sometimes gulls cross the coast in a loose V. Inland, a flock of starlings can gather into a dense, turning ribbon, stretch out and pass from view. Sandy faces taper into scrub, groves gather along ridges, settlements occupy level ground, and sheltered water opens out to sea. The song tempo sets the pace. Each stretch has its own elevation, light and chance of rain.

**Compass** shows the same journey as GLO. Small stars drift behind the route at different speeds. The warm white star marks the music now. More activity takes it higher and more brightness takes it right. The solid blue path traces up to four past moves. The dotted gold path suggests four possible moves ahead. The four waves follow the layers, easing up and down with their sound. Watching this view leaves the journey unchanged.

**Afterglow** draws four coloured lanes. Higher notes sit higher in each lane. Notes light up when they sound. The last bar drifts to the left and three bars of possible notes approach from the right. The forecast can change with the music. For compatibility with older firmware, keep a copy saved in Train Ride or Contour.

## Choir, ensemble and help

- In EDIT → SOUND → PATCH, turn ALGORITHM to VOICE. Pad includes Open Aah, Round Ooh and Plainchant. Drone includes Low Ooh, Chapel Aah and Cantus. These use JIANT VOICE. The four SOUND controls shape the starting vowel, glottal buzz, breath and formant shift. EDIT opens the second vowel, morph time, resonance and randomness. On HOME, VOWEL offsets the starting vowel.
- The new PRESETS entries follow Night Garden. Window Seats is a 58 BPM D-major piano miniature with Ooh, chip drone and harp. Stone Cloister is a D-Dorian vocal line over a low Ooh pedal with harp and air. Both leads start in AUTO. On Stone Cloister the Pad PATTERN mode CHANT generates a new contour for each phrase, with a reciting tone, neighboring notes and a cadence. Factory recall starts a fresh take. A saved user piece keeps its seed and any recorded MANUAL steps. Tidal Loom pairs evolving FLOAT synthesis with Porcelain and reed bass in F Lydian. Kite Strings is an A-major harp and soft organ piece with a Euclidean pulse.
- Press SCL on HOME for ENSEMBLE. HOME held + SEQ also opens it from another page. Each row shows that layer's post-level mixer peak and voice state. NOTE is a gated voice, REL is its release, TAIL is a pending sound change, and REST is an idle source. Shared reverb and echoes can continue during REST. Knobs 1–4 directly mix L1–L4. Turn SELECT to highlight a row and press REC to stop or resume that layer. On HOME, select a layer and hold HOME while pressing REC to stop or resume it. A square marks a stopped layer in ENSEMBLE and HOME. Stop releases its voices and blocks new notes, including MIDI, while the other layers and transport continue. The switches last for the session. Gains and stored patterns are preserved. GEN% measures voice rendering and FX% measures the drive, grain, filter and EQ inserts. Shared FX shows the common effects returns. These figures use one core’s time per audio block. The HOME CPU meter measures elapsed time across both cores. SCL or HOME returns to HOME.
- Hold HOME and press EDIT for the current page's knob guide. In the desktop emulator, hold **7** and click **EDIT** on the panel. Tap HOME to return to the same page. The four encoders do not edit while reading help. PLAY still controls transport.
- On manual pitched PATTERN, SELECT inspects a step. Knobs 2–4 control SPEED, NOTE and VELOCITY; knob 1 is unassigned. A positive NOTE turn on a rest inserts a note from the current voicing. ARP clears it. For manual Drums the knobs select step and lane, set a hit or rest and adjust swing. In AUTO STEADY Texture the controls are mode, noise colour, drift and filter cutoff.
- Drum ENV exposes hit decay, tone, FM attack and noise. Its SOUND → DETAIL → PLAY knobs mix the four sequenced drum voices. Sample ONE-SHOT ENV exposes start, end, gain and edge fade. Analog FX cutoff edits the synth's own filter. On a generated chord the PLAY group offers chorus amount alongside glide, transpose and pan.

- Departure Hall follows Kite Strings in PRESETS. It opens at 54 BPM in C major using C, D, E, G and A. Two felt pianos play in different registers on five- and eleven-step cycles. Round Ooh and Cedar Triangle enter on their own cycles. GLO → GENERATE starts on ODD LOOPS. HOME's lit keys edit the pitch pool for all four parts.
- In a Pad layer's SOUND page, ALGORITHM proposes Glass Haze at position 4. Amber Brass, Cedar Triangle and Umber Pulse are positions 14–16. On HOME, WARMTH closes the low-pass filter as you turn it up. On SOUND, DETUNE sets the oscillator separation and CUT opens the filter directly.
- Old user slots containing FM Glass Haze play those saved parameters. To hear the revised sound, select a neighboring Pad patch and turn back. Load the factory Stone Cloister to hear the new chant. A previously saved manual performance still plays its original notes.

Save **v4 is 1420 bytes**, within the existing 3840-byte A/B capacity and unchanged eight-slot sector bounds. v1–v3 1400-byte records migrate with flat layer EQ and a 3000 ms cap. Older pre-v4 firmware cannot read v4; v0.5 may reject new Noise Texture recipes 2/4. New recipe indices above 7 also require v0.7. The new Pad IDs, revised Glass Haze and CHANT mode require this checkpoint to recall reliably. Preserve old pieces/exports and separate emulator state for rollback.

The pinned HAL/emulator model knobs 1–4 as quadrature encoders; only MASTER is an absolute ADC pot. No analog wiring or external input was invented. The generic absolute selector decoder remains separately tested.

FLASH STATUS: NOT AUTHORISED. This is an emulator control card; no physical device testing, save or installation is requested.

## Garden and Tono sounds

- Select **Garden** with PRESETS and confirm with REC. It starts in D Dorian at 72 BPM. In another piece, choose GLO → GENERATE → RHYTHM → GARDEN to use its timing and pitch choices with that piece’s current layers.
- On EDIT → SOUND, Pad has Garden Rhodes, Sunroom Keys and Linen Pad. Drone has Skylight. Bells has Garden Bell, Willow Tine and Dew Bell. Bass has Garden Pedal and Linden Bass. Drums has Garden Pulse. Turn ALGORITHM on PATCH and press REC to switch sounds. After applying a sound preset, its name appears beneath the patch title on SOUND.
- In GLO → MASTER FX choose PLATE on the reverb bank or SHORT ECHO, TWO HEAD or ECHO+TAPE on the delay bank. The layer sends and shared return controls set how much you hear.

HOME Master SPACE changes room size, width and layer sends. K2 DENSITY controls how often sequenced notes sound. Hold HOME and turn K2 for ECHO, which changes return level, repeats and sends. MOTION couples chorus, reverb modulation and stereo movement. WARMTH rounds attacks, adds drive and darkens overtones and repeats. Each piece starts from its saved mix. Layer controls use the patch's own synthesis engine and role. On vocal patches VOWEL sweeps the formant, and SAMPLE retains its dedicated pitch control.

When a Bass or Lead shows **Glide** on HOME, K3 edits the same slide time as SOUND → Play → Glide. Try a WALK bass line with alternating pitches. CHORD plays polyphonically, so two notes on separate voices can start directly at their own pitches. On the dedicated acid controls K3 edits Env Mod. Other roles use K3 for sustain, ringing tails, drum noise, texture or stereo movement. Layer Space sweeps its room and echo sends around the patch’s saved mix. Master sends and existing tails can still be audible.

Hold HOME on Master for **Low EQ**, **Echo**, **Mid EQ** and **Tempo**. The two EQ knobs adjust the corresponding bands in GLO → Master FX → EQ by 1 dB per detent, from −24 to +18 dB. Tempo uses the song’s 40–140 BPM range in 1 BPM steps on Internal. With a clock connected it shows the sender’s tempo. Release HOME to return to Space, Density, Motion and Warmth.

On EDIT → LFO, SELECT jumps between categories and knob 4 browses destinations inside the selected category. For Open Aah choose Instrument → BREATH. For grain amount choose Grain → MIX. Both controls route immediately. Raise DEPTH to hear the movement. Continuous parameters move around the edited value. Pattern changes take effect at their next scheduled event, and note modulation preserves rests. Each layer stores a route for each LFO. Changing patch loads the new patch’s default route.

While editing a layer, turn a parameter knob and then hold **HOME** and tap **LFO** to open LFO with that parameter linked. For example, turn FREQ in Layer FX → Layer Filter, then press HOME + LFO to sweep that filter. Its frequency knob moves in 100 Hz steps above the 80 Hz minimum. Successful links alternate between LFO 1 and LFO 2 on that layer. The editor opens the assigned lane. Both lanes keep their waveform, rate and depth. Each layer remembers its own last knob edit until its sound is replaced or restored. If the last edited control has no LFO destination, the current destination stays selected and the screen shows a notice.

**Read a linked knob.** A chain and **1**, **2** or **1+2** identify the active LFOs. The small value beside the chain is the base you edit. The larger value below follows the modulation. With both depths Off the knob shows only its base. On the LFO page **MIN** and **MAX** estimate the destination limits from the base and both depths. **NOW** follows the current value. The two waves can peak at different times, so you may never hear both extremes. A changing patch, envelope or mix can also move the sound beyond that estimate.

**Try a switch.** On a Manual bass or lead step, turn K1 SLIDE IN, press **HOME + LFO**, choose SQR and raise DEPTH above 50. One half of the wave flips the saved state and the other keeps it. Try SIN for shorter windows. On Manual drums turn K3 HIT to link the selected lane. Slide and Hit act on each step as it plays. The knob previews the highlighted step at the current LFO phase. Your written pattern stays intact. In Sung Lyrics, apply Song or Drift first, then use **HOME + LFO** on HOLD. The voice checks Hold at each line ending. A pending lyric stays in the editor. Global switches, transport and layer locks remain manual.

On HOME, hold HOME and tap GLO to switch Auto Travel on or off. The toast shows its new state. Your timing unit and interval are retained.

In GLO → COMPASS → EDIT, turn SELECT to Handoffs and use K2 to switch between CROSSFADE (default) and RELEASE. K1 TAIL TIME spans 0.25–30 seconds in quarter-second steps. Crossfade uses two existing mixer parts for outgoing releases. When both are occupied, further layers retain their releases on their original parts. Auto notifications show which layer changed, the previous and new role or sound, and the handoff used. Rhythm, phrase, interplay, Generate preset and travel changes have their own notifications. One shared FX section processes the mix. The mode is a device preference and the duration belongs to the piece.

EDIT → FX → GRANULAR uses MIX, LENGTH, PITCH and SCATTER. Two overlapping grains read the layer's recent audio. Texture GRAIN and Sample BLUR bring it up most strongly. Bells SHIMMER and Pad/Drone SPACE add a smaller amount above their centre. Master MOTION adds a little grain to bells, textures and samples. During SOUND edits MASTER adjusts the edited layer on the first physical turn. HOME shows an orange MASTER label when its four knobs control the full mix.

New acoustic patches are Solo Violin, Chamber Cello, Tenor Sax and Concert Flute under Pad, Bowed Cello under Drone and Kawai Grand under Bells. All five recordings are also available as Sample sources. Shore Wash, Rain on Tin, Ember Bed and Window Draft join Texture. They use the continuous foundation pattern.

### Compare dry and processed sound

Hold HOME and tap FX while playing. The footer shows **FX BYPASSED**. Repeat the shortcut to hear the processed mix again. The dry monitor takes each voice before layer drive, granular, EQ, auto-pan and shared effects. It retains synthesis, envelopes, pitch modulation, level, pan, solo and output protection. Effects keep running during the comparison. SAVE captures this monitoring choice with the song. In fm1-live hold **7** and tap **1**. **F3** records the monitored output.

Both EQ pages show the measured spectrum from 30 Hz to 16 kHz with the gain curve drawn over it. The master view measures both channels.

The Texture role includes ten recorded-grain beds. On EDIT → SOUND, turn ALGORITHM to choose a texture family, then REC to apply it. Turn PRESETS to browse its members. Each has a live listening cue. REC applies the displayed sound and HOME cancels. STEADY holds it continuously; recorded manual rests release it. Ocean Beads and Undertow use an ocean drum, Cabasa Silk and Wire Brush a cabasa, Wood Rasp and Dry Timber a guiro, Seed Rain a shaker, Clockwork and Distant Cogs a ratchet, and Bowed Sheet a suspended cymbal.

### Live travel and space

On a layer’s FX → DELAY page, knob 1 sets that layer’s send and knob 4 chooses the shared echo type. GLO → MASTER FX → DELAY also controls its time and feedback. PING PONG alternates channels. SLAPBACK keeps repeats short with low feedback. The delay and reverb diagrams sketch the response to an impulse. PAN shows the smoothed position actually applied to the sounding layer.

Auto Travel skips sound, macro and role changes for the layer whose EDIT screen is open. It can evolve that layer at the next eligible change after you leave EDIT.

### Recording the stereo mix over USB

Connect the FM-1 directly to the Mac with a USB data cable while running Tono. In QuickTime Player, open **File → New Audio Recording** and choose **TONO** as the input (**JIANT** on earlier builds). Start playback on the FM-1, check the recording meter, then record and save. In a DAW choose the same device as the audio input and record stereo inputs 1/2. At 44.1 kHz the USB path sends the instrument’s stereo master mix.

### Voice sampling

On a Texture layer, browse to Radio Check with ALGORITHM and confirm with REC. It repeats at its recorded speed by default and is also a source in Sample.

On Sample → Sound → Source, select MIC TAKE with ALGORITHM + REC. REC now starts USB capture. Sing one held note and press REC to end early, or let the 1.44-second buffer fill. Recording starts on signal. A second REC confirmation protects an existing take. An empty input keeps the previous recording. The display shows the detected root or the C4 reference for unpitched audio. All Sample layers using MIC TAKE share that song's recording.

EDIT opens Playback. STYLE chooses keyboard tracking or ORIGINAL speed. PITCH transposes in semitones. LOOP selects Off, Forward, Reverse or Bounce. XFADE blends forward or reverse loop seams. One-shot ends at the trim boundary. The source page sets Start, End, Gain and Fade. Existing layer EQ, delay, reverb and granular controls process the sample. Save a song using MIC TAKE to store its audio inside its existing user slot.

With a layer selected on HOME, move MASTER to set its level, then press HOME + LFO to route its LFO to VOLUME. The same shortcut works after adjusting the layer level in SOUND. At full VOLUME depth the displayed crest reaches the saved level and the trough reaches silence.

### Lead and Bass

In EDIT → MODE, turn ALGORITHM to Lead and press REC. In SOUND, turn ALGORITHM to propose a voice and REC to select it. Lead plays in a melodic register and follows the song's generator. Its four performance controls are Warmth, Motion, Glide and Space. Bass includes four additional voices, with Acid Undertow and Acid Ribbon offering separate bass and lead interpretations of resonant analogue synthesis.

On HOME, select a layer. Hold HOME and turn ALGORITHM in either direction to open on **1 Keep layer / change sound**. Auto Travel proposes the next sound for this layer in the current journey. Turn ALGORITHM clockwise once for **2 Change layer**. Tono proposes a new role and sound for this part even with Auto off. It considers the other roles, preserves a harmonic foundation and protects personal takes. Turn left to return to action 1. Both proposals are fixed while the menu is open. REC commits immediately when stopped or on the next bar during playback. HOME cancels. Keeping the role retains its sequence. Changing role starts an automatic pattern with the destination register, EQ and grain settings. Both preserve mixer level and pan.

On Acid Undertow and Acid Ribbon the four layer performance knobs are Cutoff, Resonance, Env Mod and Decay. In a manual pattern select a step, turn knob 1 to enable Slide In and use velocity 96 or higher for an accent. A preceding sounding note supplies the start pitch of a slide.

With GLO → GENERATE → PHRASE set to ACID LINE and a Bass or Lead pattern on AUTO, rhythm cues open short monophonic phrases. The generator takes its tonic from the current chord and snaps melodic turns into the song's note pool. A seeded motif has a recurring opening and a changing ending, then renews after four 16-step cycles. Layer speed sets the subdivision, and density controls how many spaces are filled. Try Euclidean rhythm, Acid Line phrasing and 1/16 at 96 BPM to hear the audition feel. Capturing a playing acid line into a manual pattern carries the notes, velocity accents and slide-in steps into the editor.

### Quiet arrangements
For a quiet section, choose Sparse Echo from PRESETS or dial in one of these combinations in GLO → Generate and save it in a user slot.

| Generate preset | Rhythm | Phrase | Interplay | Variation |
|---|---|---|---|---:|
| First Ferry | Odd Loops | Call Answer | Stagger | 28% |
| Mars Symphonies | Tidal | Wander | Blend | 36% |
| Slow Pulse | Slow Clock | Locked Loop | Blend | 24% |
| Sparse Echo | Sparse | Locked Loop | Blend | 32% |
| Broken Talk | Broken | Locked Loop | Sparse Talk | 25% |

### Follow the score in GLO → Generate

Under **Interplay**, compare the density of the four parts over six bars. Each bright mark represents a beat with at least one attack in the example. Tide Together shows its swell and shared rest. **Orchestra** has a moving eight-bar score. Thick marks show attacks, thin lines show held notes and the white cursor tracks playback. The notes ahead can change. A centred prompt appears when playback is stopped, a change is pending or Orchestra needs two free Auto melodies.

### Counterpoint

**Try it on The Blue Hour.** On HOME in Garden, turn PRESETS one click right, then SELECT three clicks right. Confirm with REC and start PLAY. Open GLO → GENERATE, turn **PRESETS** one click right and check **Counterpoint Auto**. The coloured numbers beside **Switch to Auto** show which layers will switch. Their written notes stay in SEQ. **Already on Auto** means the indicated layers get a fresh melody without switching source. The header shows when the take begins. The card shows whether Auto turns on, the handoff and how much can change. Press **REC** to apply, or **HOME** to cancel. When playing, the change lands at the next four-bar mark. When stopped it is ready for PLAY.

**K2 → Counterpoint** changes only the phrase played by eligible Auto layers. It keeps your rhythm, interplay, variation, layer sources and Travel settings. On an entirely written song like Moon, use the preset below to hear a new take.

**PRESETS → Counterpoint Auto** is the only setup that starts a fresh take. Pitched parts move to Auto a beat apart on their own grids. Their written notes, velocities and speeds stay in the song. To hear a written part again, select that layer, open Pattern with SEQ and press SEQ again. Drums, textures, samples, dedicated singers and arpeggios keep their parts. A user generator slot recalls just the four Generate settings, even when its phrase is Counterpoint.

| Generate preset | What you’ll hear |
|---|---|
| Counterpoint Auto | Pitched parts trade a theme. Auto starts with your current pace and memory. |
| Garden Original | Independent loops drift in and out of step. |
| Sparse Echo | A short motif returns with space between notes. |
| Acid Hocket | Short, accented runs and slides on Auto bass or lead. |
| Window Light | Three-step and seven-step pulses cross and fill each other’s gaps. |
| Orchestra | Two or more free Auto melodies take turns calling and answering. The lead rotates every eight bars. |

The other five presets keep written patterns, sounds and Travel settings. The preview shows the rhythm, phrase, interplay and variation before you apply it.

Counterpoint chooses parts by their musical roles. A bass or drone can anchor the harmony while higher voices pass a short theme back and forth. The sound envelopes, glide, reverb and speeds help shape the writing. The theme can come back before the next one begins. K1 can thin the upper lines, K3 changes who plays together and K4 influences the next theme.

**For an immediate take**, choose the Counterpoint Auto preset. It sets Tidal, Counterpoint, Blend and Variation 53, brings in eligible pitched parts and turns on Travel Auto. Your Pace, Change, Memory and Timing choices stay in place. This explicit take can bring in written parts even with Written set to Keep. The original notes stay in SEQ.

**For a gradual change**, set Change to Wide or Endless. A Counterpoint passage can enter and leave as the music develops. Set Written to Evolve for eligible written parts. To stay with Counterpoint on existing Auto parts, set K2 in Generate to Counterpoint and choose Subtle or Gentle on Travel.

To bring back one written part, select its layer on HOME, press SEQ to open Pattern, then press SEQ again for Manual. REC on an Auto Pattern captures new steps. To restore the whole original arrangement, recall the song again. Use SAVE in a different slot to keep both.

### Pitch memory in GLO → Generate

K2 selects Locked Loop, Drift Loop or Markov Walk. Try Sparse Echo under PRESETS to hear Locked Loop with long spaces between cues.

Locked Loop repeats eight attacks relative to the harmony. Drift Loop replaces an entry on about 16% of attacks. Both can remember percussion choices. Markov Walk listens to the first sixteen generated pitches per melodic layer, then draws from learned one- and two-note transitions within the current scale. The chosen rhythm and interplay still place the attacks. Manual sequences retain their own notes.

The factory bank retains all 23 combinations. Auto can weave in a Counterpoint passage without loading the Counterpoint Auto preset.

On GLO → Generate, SAVE opens four global user generator slots. SELECT or PRESETS chooses a slot. REC stores the four displayed generator settings. An occupied slot asks for REC again. HOME cancels. During playback the captured settings persist when playback stops. Recall a user slot after the factory recipes with PRESETS, then REC. A playing song applies the recall on the next four-bar boundary.

On HOME, K2 sets Density for the selected target. Master thins the whole
score and a layer thins its own new attacks. At 100% the authored rhythm
plays in full. Existing notes and effect tails finish naturally. Hold HOME
and turn K2 to reach its original sound macro (Echo on Master). On a layer,
turn any HOME knob, then press HOME + LFO to link that control. Set DEPTH
on the LFO page to hear modulation. Each song saves its four layer densities.

GLO → Generate shows a miniature score for the pitch-based phrase modes.
Gaps and slides identify Acid Line (9), three passes of one motif identify
Locked Loop (10), highlighted substitutions identify Drift Loop (11), and
recurring notes with different continuations identify Markov Walk (12).
These diagrams illustrate each rule and stay steady while browsing.


On a HOME layer, hold HOME to reveal the alternate knobs. K1 ATTACK fades
new notes in. On drums and samples in ONE-SHOT mode K1 LOW EQ adjusts bass
weight instead. K2 keeps the original role macro. K3 MID EQ cuts or boosts
the middle band by up to 12 dB. K4 DRIVE adds distortion before the shared
effects. Each movement edits that layer and can be linked with HOME + LFO.
Release HOME to return to the normal knobs.


**Master limiter.** In GLO → MASTER FX turn SELECT to LIMITER. K1 sets the peak ceiling (−18 to 0 dBFS). K2 sets the release time. IN and OUT show peaks at the limiter, before master EQ and output trim. GR shows how much both stereo channels are being turned down. The history dips as attenuation increases. The default is the original Tono ceiling (about −6 dBFS) and recovery (about 186 ms).

**Layer saturation.** Select the layer on HOME, press FX and turn SELECT to Drive. Choose Soft Knee with K1. Raise K2 DRIVE to bring out the rounded buzz of a loud held chord. The circuit compensates its level as you turn it up. K3 TONE softens or lifts the highs, with the original curve at centre. Use MASTER on that layer to set its final mix level independently. DRIVE at zero is dry. HOME + FX auditions the signal before this insert, and a saved song recalls the circuit, amount and tone.

**Layer filter.** Select a layer on HOME, press FX and turn SELECT to LAYER FILTER. K1 chooses Off, LP, HP, Bell or Band-pass. K2 sets the frequency from 80 Hz to 16 kHz. For LP and HP, K3 adds resonance. For Bell, K3 cuts or boosts up to 12 dB, and K4 changes the width of the affected band. At 0 dB a Bell passes the original signal. This stage follows drive and granular processing and feeds the layer EQ and shared sends. Read the live layer spectrum from low to high. The filter curve shows which frequencies pass as you change mode or cutoff. SOUND → EDIT → Filter uses the same knob order for the synth filter. Its frequency follows the engine’s wider control range. Older patches with BP or Comb keep that mode until TYPE changes. Patch distortion remains available under FX → Drive. The analog oscillator’s own drive is on SOUND → EDIT → Engine. Save the song to recall its limiter and four independent layer filters.

On EDIT → SOUND, PRESETS offers variations tailored to the current patch or sample source. Original recalls the factory treatment. Other entries can change the oscillator voices, envelope and effect sends. Try a held chord to hear beating and sustain, or short notes to hear the attack. Lower Choir and Upper Choir are original synthesized ensembles. Choose them from Pad for sustained notes or Sample to change the loop and trim. Ocean Air, Paper Grain and Ocean Beads group eight, six and seven sounds respectively. Browse past the family members to reach the voicings of the member you are playing. Select its name again to recall its original voicing. A saved song recalls the specific texture and sound parameters you played.

**EQ displays.** Both the layer and master EQ show a filled, live frequency spectrum beneath the EQ curve. The horizontal axis runs from 30 Hz to 16 kHz. The line includes the three band settings and output trim. Layer EQ measures the layer signal after its inserts and EQ, before the mix. Master EQ measures the stereo output and shows the stronger channel at each frequency.

**Layer tremolo.** Select a layer on HOME, press FX, then turn SELECT to TREMOLO. Turn PRESETS to browse **Low swell** (0.33 Hz sine, 25% depth), **Mid pulse** (1.99 Hz triangle, 55% depth, 45 degrees of stereo phase), or **High chop** (4.62 Hz square, 85% depth). Low swell and High chop pulse both channels together. Press REC to apply the setting to this layer or HOME to cancel. K1 sets the rate in Hz, K2 sets depth, K3 chooses the wave, and K4 sets the phase offset between left and right. Try a slow Sine at 40% depth with 0 degrees for an even swell. Turn PHASE toward 180 degrees for alternating sides. Depth at Off gives unity gain. The effect runs independently of transport and both layer LFOs. Songs recall all four controls, including settings prepared while depth is Off.

## Evolve a manual melody

Select a pitched layer and press SEQ to open Pattern. Press SEQ again to switch from Auto to your manual steps. REC starts step entry. Turn SELECT to a step and play its note. REC finishes entry. Press EDIT for **Evolve melody**. The MODE knob selects Off, New ending, Answer, Drift or Arp. EVERY sets the interval to 2, 4, 8 or 16 passes through this layer’s pattern. STRENGTH selects 1–8 sounding notes for New ending and Drift. New ending varies the last selected number of notes. Answer varies the pitches after the opening note. Both return to the written phrase on the following loop. Drift carries its pitch changes forward. The live pitch grid highlights them in orange and marks their written pitches in grey. The modes follow the piece’s note pool and preserve rests, velocities and slides. EDIT returns to the steps. Off plays your original again. REC keeps the pitches you hear as the new manual phrase and turns evolution off. SEQ switches between Auto and Manual.

**Manual Arp** plays a recorded melody in either of two ways. Turn STYLE to **Phrase** to cycle through its distinct pitches on the written rhythm. ORDER sets the direction and RANGE spans one to three octaves. Choose **Chord** to start on each written pitch and fit two to four HITS inside its step, using the current song chord for the replies. Rests and step velocities follow the recording in both styles. The grid shows the written notes in grey and the arp in the layer colour. The label above the grid shows Fixed or the active variation. Turn MODE to Off to hear the original. EDIT returns to the step editor. SEQ resumes Auto and keeps your written steps.

**Arp / Evolve** varies the notes going into either arp style. With MODE set to Arp, turn SELECT one click. Set MODE to New ending, Answer or Drift and choose EVERY and, where shown, STRENGTH. Orange shows the changed pitches. Phrase rebuilds its pitch list from the variation. Chord starts each step on the varied pitch before adding its replies. Turn SELECT again to see the arp output. Off on Arp / Evolve restores the written notes and leaves the arp running. REC cannot overwrite your steps on either arp page.

Existing saved arps keep their original sound. A song saved with Arp and a variation together needs this firmware or later. For a copy that opens on an earlier Arp release, set Arp / Evolve to Off on each affected layer before saving.

Turn an Arp knob and press **HOME + LFO** to assign it. In Auto this works for Mode, Speed (Steady timing), Order, Range, Source, Timing and Gate. In Manual it works for Mode, Style, Order, Range and Hits. Assignments alternate between the layer’s two LFOs. Raise DEPTH above Off and adjust RATE to hear the movement. A linked knob shows its base beside the chain and its live value below. Press LFO on its page to switch slots, or set a slot’s DEPTH to Off to bypass it.

## Saving and computer backups

SAVE writes a song to a user slot. To back up the Tono slots together, make a whole-flash backup in FM-SWITCH. Over USB, Tono 0.95-opt supports device identification, preferences and the legacy JIANT archive. Edit steps and change layer sounds on Tono’s panel.

### Uta Choir

**Sung factory songs.** After Low Tide Glass, Sal en la Ventana sings the Spanish shore song over nylon harp and cello. Patio de Hojalata sets the Spanish garden song to wooden plucks, bass and brushes. Radio de Papel uses Japanese Drift verses with Spanish pronunciation over a porcelain arpeggio. The singer is on layer 1 in all three. Its editable melody starts in Drift.

For a rhythmic duet, recall **Suela de Papel** (Spanish) or **Yoru no Kippu** (Japanese) from HOME with PRESETS and REC. Layers 1 and 2 sing separate lines. Select either layer and open EDIT → SOUND → Sung Lyrics to change its words. **Trabalenguas** uses all four singers as percussion.

Choose **Pad → Sound → Uta Choir**, press REC, then EDIT on Sound to open **Sung Lyrics**. K3 changes the singer’s pronunciation and keeps the words. For example, a Spanish voice can sing a Japanese lyric. PRESETS browses phrases, your saved line, two songs and Drift in the selected voice’s language. K2 selects **Phrase**, **Song** or **Drift**.

**Current** is the layer’s applied selection. **Proposed** is a draft. A song shows its form and title, for example **Song - Shio no uta**. REC pulses when you can apply the draft. Press **REC · Apply** to sing that draft on this layer and stay in the viewer. **HOME · Cancel** returns to Current. From Current, **HOME · Back** leaves the viewer. Save the song to keep a change across recalls.

**Phrase** repeats one editable line. SELECT moves the cursor, K1 edits a letter, OCT+ inserts a space and OCT− deletes. Enter up to 31 plain letters, using romaji for Japanese. A lone hyphen sustains the preceding syllable. **Song** repeats eight lines. **Drift** generates successive verses. Both show surrounding lines, with the current line in the theme accent. Turn SELECT to read back or ahead while playback continues. In Drift you can read up to four lines ahead of the singer. Scroll back to the current line to follow it again. Turn K4 HOLD on to repeat the sung line, then off to advance when it ends. Hold applies immediately to the current lyrics, or with REC for a proposed selection. Hold is temporary. HOME + EDIT opens MAN. EDIT continues to Engine.

### Playing an opera voice

Select a Pad layer and turn ALGORITHM to Veiled Mezzo or Open Aria. Use the usual REC confirmation to load the proposed sound. Hold one key or trigger a sequenced note. On EDIT → SOUND the knobs are SWELL, BUZZ, BREATH and SHIFT. SWELL lengthens the opening of the vowel on a held key and scales the gesture to shorter sequenced gates. HOME + EDIT opens the contextual MAN card.

## Ensemble replies and Orchestra

On HOME press SEL, then EDIT for Reply Links. Turn SELECT to pick the receiver. K1 selects its caller or Off, K2 chooses Answer or Echo and K3 sets Beat or Bar. EDIT returns to the meters. A written pattern or drum pulse can call. Link several receivers to one caller or pass a phrase on. Each phrase visits each layer at most once. Routes save with the song.

Try three rising notes followed by a rest, with an Auto bell answering. Echo carries up to eight distinct attacks, including their accents and gaps, into the receiver’s register. Wide melodies move together by octaves where possible. Answer can turn the melody around, quote its opening or take it higher. It settles on the live chord and gives a single note a two-note answer. Over eight bars the replies tighten and then soften.

A rest can close a phrase early. Beat comes in on a beat and leaves one extra beat if the reply would double a written loop. Bar waits for the next downbeat. A second phrase can queue while the first plays. Ready means listening, Queued means waiting for an entrance and orange Echo or Answer marks a played reply. Silent means the caller is unavailable. For Blocked, enable an Auto melody or drum layer without Arp and check mute, solo and stop.

On GLO → GENERATE turn K3 to Orchestra. Until playback starts, the score shows an example under the PLAY prompt. During playback a new selection starts on the next four-bar boundary. Follow the white line across the four rows. In the first eight bars, solo calls and answers take four bars, quicker duets take three and a shared chord closes the phrase. The lead then rotates. The switch to duets can move a bar earlier or later. The players can pick up a tune from a written part, while drones sustain through the exchanges.

Orchestra needs two free Auto melody parts. Drums, manual, arpeggiated, texture and sample parts keep their own music. A Reply Link takes priority on its receiver. During an exchange Tono can bring a quiet Auto soloist forward or soften a loud one. These temporary moves leave the saved gains and stereo positions intact.

## Follow a MIDI clock

1. Stop playback. Press **GLO**, then **SEL** twice for **Harmony**.
2. Turn **K4 Clock** to **USB** for a computer or **MIDI In** for the FM-1’s TRS jack. Turn it back to **Internal** for standalone play or Symbiosis. Only the chosen input controls timing. Either input can still play notes.
3. Send MIDI Clock and Start from the other instrument. Tono plays step one on the first timing pulse after Start. **Clock ready** means pulses are arriving while stopped. If the sender only sends clock, tap **PLAY** just before its downbeat. **ARM** waits for the next pulse. Tap again to cancel.
4. The four marks under the note pool show the beat of the current 4/4 bar. **HOME** shows **USB** or **TRS** with the incoming tempo. Harmony K3 and Master’s HOME + K4 show that tempo while synced. To edit the song’s own tempo, stop and return K4 Clock to Internal.

**Stop** releases the playing parts and lets tails fade. **Continue** resumes from the held position. **Start** and a local **PLAY** start a new pass. Hold PLAY for the usual panic fade. If pulses disappear during playback for half a second, Harmony shows **Clock lost** and HOME shows **!**. Send Start or Continue, or tap PLAY to rejoin. Pulses alone cannot restart playback.

The source stays selected across song recalls and resets to Internal at power-on. Saving a song keeps its own tempo. Auto, Arp and queued changes follow the external beat. Delays set in seconds and the session timer still use elapsed time. A sender can set a faster tempo than the internal 140 BPM limit. This is clock input with Start, Stop and Continue. There is no MIDI clock output or song-position seek.

## Symbiosis on two FM-1s

Each instrument plays its own song. In Dialogue the two Auto engines can steer each other’s next decision. A part can borrow a short melody and Bono can answer its rhythm with the kick and snare. The parts keep their written notes and patches. Auto can still choose new sounds as the set develops.

1. Choose a song on each FM-1. Stop both transports. On Tono set **Harmony → K4 Clock** to **Internal**. On the first **GLO** page, turn **K4 Auto** on for each instrument that should receive Dialogue suggestions. Use a sound lock to keep a part out of the phrase exchange.
2. Connect both over USB and select the listening output on the Mac. **Mute on link** silences the FM-1 speakers and headphone jacks while USB audio stays live. Press **G** on the Mac to toggle it.
3. In Symbiosis 0.4, choose **Dialogue** or **Classic** before **Link & play**. Classic keeps the original linked performance. If either side lacks Dialogue, Symbiosis uses Classic. Set the pulse on the Mac.
4. **Hold changes** pauses new exchanges and Auto decisions. **Resume changes** lets them continue. **Manual** hands you the faders and EQ while the musical exchange continues.
5. Turn down the instruments before **Detach**. Both continue the current arrangement with local sound and independent Auto. **End set** stops both. If sync disappears for two seconds, a muted instrument stops quietly and an unmuted instrument continues locally.

On the FM-1, open **GLO → Harmony → HOME + EDIT**. Turn SELECT to the Tempo card for the transport reminder. Standalone playback needs no app. The firmware keeps USB MIDI and stereo USB audio at 44.1 and 48 kHz. The development serial console is disabled to leave room for the link. The supplied desktop emulator starts with host MIDI disabled.
