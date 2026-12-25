# Changelog

## 1.0 (2026-12-25)

### New
- MACRO page: press HOME, then HOME again. Each of the four knobs holds a macro (WIDTH, RES DRIVE, PAN, FILTER SWEEP, OSC MIX or MOVEMENT) or any parameter. SETTINGS > MORPH > MACRO KNOB 1 to 4 picks them, on the unit and in the editor.

### Changed
- The note number on the screen follows the sound as it plays, with MORPH where it stands, and many sounds play more notes.
- When MORPH moves to a heavier sound, one held note fades to make room.
- The LADDER in the TWIN FILTER rings at the cutoff the screen shows.
- ANALOG WARMTH keeps its colour from one note to a full chord.
- More headroom: the output is 3 dB lower and loud chords stay clean.
- SUB BUS and DELAY MIX glide when you turn or modulate them.
- OCT- and a knob puts a card on its default with MORPH on too.
- MIDI LEARN and the editor use the names on the unit's screen.
- The editor's loudness meter follows the patch.
- FM-1 Big Screen: the buttons and keys pressed on the computer reach the unit.
- Fixed: clicks on fast DELAY FEEDBACK changes, on two quick ROLLs, at the start of a note with DIRT on FOLD, and in the headphones.
- Fixed: a quiet thump after the last note and faint ticks at the end of a tail with ANALOG WARMTH.
- Fixed: the last row of the SETTINGS list, SYSTEM, was cut off.
- The installer page fits a phone's screen.

### Compatibility
- Patches, patterns and settings saved with 0.3.3 stay as they are.
- A patch that uses the LADDER can sound a little different, because the filter now rings where the screen says.

### Known
- The button lights can dim while a key is held.

## 0.3.3 beta (2026-12-12)

### New
- FM-1 Live and FM-1 Big Screen: L/RRY's screen, lights and panel on a computer, over USB (FM-1 Big Screen by Patrick F. Kellogg, PANEL OUT by PolarPatch, both MIT).
- SUB OSC BUS is a matrix destination.

### Changed
- New patches: #104 DUST CHOIR, #105 CHAPEL RUST, #126 NIGHTSHADE and #127 COMPANY TOWN.
- Several patches have a new MORPH end or a cleaner sub bass, and levels are balanced across all patches.
- The pans of both filters and both dirt stages keep the sound's loudness and the place of every source.
- Patterns follow the patch's TRANSPOSE, as the keys and MIDI do.
- The 9 filter routings are under ROUTING, the switch for CHORUS, DELAY and REVERB is called EFFECTS.
- DIRT A sits right before DIRT B, and the reverb's MIX is on knob 1.
- The patch name shows on the FX and GLO pages too.
- The editor finds L/RRY on any MIDI port.
- The computer shows the unit as "FM-1 LRRY".
- Fixed: a short gap when MORPH jumps from one end to the other on heavy patches.

### Compatibility
- A pattern you saved on a patch with TRANSPOSE now plays shifted by that TRANSPOSE. Move its notes, or set TRANSPOSE to 0.

### Known
- The button lights can dim while a key is held.

## 0.3.2 beta (2026-12-06)

### New
- Going back to M-VAVE's official V15 puts back its own patches (after Skiff by illuminus5, GPL-3.0).
- The installer finds the Donner POCKET FM.

## 0.3.1 beta (2026-12-04)

### Changed
- Every patch has its own stereo width and BASS MONO, set by its kind: basses keep their low end in the centre, pads spread wider.
- PATCH PAN stays in the centre, and MORPH leaves it there.
- STEREO FIELD has one BYPASS for WIDTH and BASS MONO; ANALOG WARMTH keeps playing.
- DIRT A and DIRT B each have a BYPASS.
- Patch levels are balanced across all patches, and several patches are revised.
- 7 patches have a new MORPH end.
- Fixed: a restart when saving a patch while playing, or when playing at full load.
- Fixed: on heavy patches with knobs moving, the unit could drop to half its sound engine until switched off and on.
- Fixed: a click when RESONANCE jumps.

### Known
- The button lights can dim while a key is held.

## 0.3.0 beta (2026-12-02)

### New
- True stereo effects: CHORUS, DELAY and REVERB keep and build on the stereo soundscape.
- BASS GUARD and SUB BUS keep your basses protected: the BASS GUARD switch keeps the low end under a resonant LADDER filter, a COMB filter or DIRT FOLD; the SUB BUS lets the sub bass go around the filters and distortion, so it stays clean.
- 12 matrix slots in total, 4 new ones for more complex sounds.
- FILTER SWEEP on the MORPH page: a performance filter, a third filter on the whole sound that also sweeps both cutoffs.
- PITCH BEND and the SUSTAIN pedal as modulation sources, ANALOG DRIFT and ANALOG WARMTH as destinations.

### Changed
- DELAY has DIGITAL and PING-PONG, REVERB has ROOM, HALL and PLATE. SPRING, SHIMMER, RESONATOR, RANDOM and OCTAVE UP are gone.
- An effect at MIX 0 or bypassed rests once its tail has died away and gives its voices back.
- DIRT DRY is a true wet / dry: 0 is only the dirt, 100 % only the clean sound.
- ANALOG WARMTH, WIDTH and FILTER SWEEP now work on the effects too.
- LAYOUT FOUR and LAYOUT 3+1 send both sources through both lanes.
- The voice count on the screen is refitted to what the unit plays clean.
- HOLD stays on when you change patches.
- The button lights no longer flicker when the unit saves; the FILTER SWEEP knob no longer clicks; no click at the start of a note when LFO 1 moves the volume; a rare restart with CHORUS, PING-PONG and PLATE all playing is fixed.

### Compatibility
- Patches that use a removed effect play the closest remaining one.
- Patches saved with 0.2.1 that use DIRT DRY are not converted: they keep the number, so they sound cleaner than before.
- Matrix slots 9 to 12 are empty in older patches.

### Known
- The button lights can dim while a key is held.

## 0.2.1 beta (2026-11-30)

### Changed
- L/RRY saves its settings under its own mark. DUELL writes its settings in the same form, so after DUELL L/RRY took them as its own (VIOLET, DUELL's favourite stars, its MIDI map); now it starts in ORANGE with its own defaults.

### Compatibility
- Updating from 0.2.0 starts the settings fresh once (colour, MENU settings, favourite stars, MIDI map); the first-start guide shows. Patches, patterns and the velocity calibration stay. Settings backups made with 0.2.0 still restore in the editor.

## 0.2.0 beta (2026-11-29)

### New
- Filter routings: 9 routings for the 2 filters and 2 dirt stages.
- BBD CHORUS, the analog bucket-brigade chorus from DUELL.
- Effects as a chain (BBD CHORUS, DELAY, REVERB, each with its own MIX).
- ANALOG DRIFT and ANALOG WARMTH: an analog feel for the digital sounds.
- Refined web editor: cleaner interface, one page for sound design; it follows the patch chosen on the unit.
- Refined UI.
- Screen reader over USB, with a reader page; the emulator speaks too.

### Changed
- Leaving L/RRY works again (#1, #2, #3): the USB port is called "FM-1 LRRY"; the installer's return to the official firmware shows the one version the unit takes (V15 or V16); DUELL installs from the installer; L/RRY accepts the shared FM-1 update loader again.
- TEMPO sits with the sequencer; one swing.
- One patch order; levels refitted.
- Smoother playing: knob moves, MORPH and chords; a chord no longer loses notes.

### Known
- The button lights can dim while a key is held.
- An occasional click on BLIND PLANET after the release and on IRIS SCAN as the knobs start.
- A few sounds are still quieter than the rest.

## 0.1.0 beta (2026-11-13)

First public beta. L/RRY starts from DUELL's code and replaces its sound engine with a stereo voice.

### New
- The stereo voice: OSC 1 and OSC 2 (SAW, TRI, SINE, PULSE, SYNC, SUPER, FM, WAVEFOLD), SUB OSC, NOISE, RING, each with LEVEL, PAN and FILTER BALANCE.
- MULTI FILTER and TWIN FILTER with their own pans, SERIES or PARALLEL.
- DIRT A and DIRT B (SOFT, HARD, FOLD, FUZZ, CRUSH) with their own pans, SERIES or PARALLEL.
- MID and SIDE per patch.
- New matrix destinations: the pans of OSC 1, OSC 2, both filters, MID, SIDE and DIRT B DRIVE.
- The ALGORITHM knob moves MORPH on every page; MENU > CONTROL > ALGORITHM KNOB picks what it turns.
- The FX page: the patch's CHORUS, DELAY and REVERB send levels.
- GLO > MODULES > SENDS switches the effects off and gives their voices back.
- Both cores play voices, and the number on the screen is measured on the unit with everything on.
- HOME shows the sound as rings in the stereo field.
- 128 new patches.
- Web installer, web editor and a browser emulator.

### Not in L/RRY (from DUELL)
- The second part and the DUEL, STEREO and LAYER modes: L/RRY is one part.
- DUELL's ten engines, PERFORM, the master compressor, INSERT, EQ and DUCK.
