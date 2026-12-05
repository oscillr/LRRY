# L/RRY 0.3.2 beta

**Try it first in your browser:** <https://oscillr.github.io/LRRY/emu/>  
**Best with headphones:** L/RRY lives in stereo.  
**Install:** <https://oscillr.github.io/LRRY/install/> (Chrome or Edge, USB, back up first)

> **A personal note.** L/RRY started before the FM-1 got popular, as my own synth on a Teensy. I designed it for myself, not modeled on any other synth I know, and then ported it to the FM-1. Now I'm happy to share it with the community.

## New in 0.3.2
- **Back to the official firmware, sounds included.** Going back from L/RRY to M-VAVE's official V15 now also puts back the official firmware's own patches, so every patch has its name and its sound again. The way it is done comes from Skiff by illuminus5.
- **Donner POCKET FM.** The installer finds the Donner POCKET FM too: it is the FM-1 under another name.

## Changed in 0.3.1
- Every patch has its own stereo width and BASS MONO, set by its kind: basses keep their low end in the centre, pads spread wider.
- PATCH PAN stays in the centre, and MORPH leaves it there.
- STEREO FIELD has one BYPASS for WIDTH and BASS MONO; ANALOG WARMTH keeps playing.
- DIRT A and DIRT B each have a BYPASS.
- Patch levels are balanced across all patches, and several patches are revised.
- 7 patches have a new MORPH end.
- Fixed: a restart when saving a patch while playing, or when playing at full load.
- Fixed: on heavy patches with knobs moving, the unit could drop to half its sound engine until switched off and on.
- Fixed: a click when RESONANCE jumps.

## New in 0.3.0
- **True stereo effects:** CHORUS, DELAY and REVERB keep and build on the stereo soundscape.
- **BASS GUARD and SUB BUS:** keep your basses protected. The BASS GUARD switch keeps the low end under a resonant LADDER filter, a COMB filter or DIRT FOLD. The SUB BUS lets the sub bass go around the filters and distortion, so it stays clean.
- **12 matrix slots:** 12 in total, 4 new ones for more complex sounds.
- **FILTER SWEEP:** a performance filter on the MORPH page. A third filter on the whole sound that also sweeps both cutoffs, darker to the left, thinner to the right.
- **New modulation sources and destinations:** PITCH BEND and the SUSTAIN pedal as sources, ANALOG DRIFT and ANALOG WARMTH as destinations.

## Changed in 0.3.0
- DELAY has DIGITAL and PING-PONG, REVERB has ROOM, HALL and PLATE. SPRING, SHIMMER, RESONATOR, RANDOM and OCTAVE UP are gone: a saved patch plays the closest one.
- An effect at MIX 0 or bypassed rests once its tail has died away and gives its voices back.
- DIRT DRY is a true wet / dry: 0 is only the dirt, 100 % only the clean sound.
- ANALOG WARMTH, WIDTH and FILTER SWEEP now work on the effects too.
- LAYOUT FOUR and LAYOUT 3+1 send both sources through both lanes.
- The voice count on the screen is refitted to what the unit plays clean.
- HOLD stays on when you change patches.
- The button lights no longer flicker when the unit saves; the FILTER SWEEP knob no longer clicks; no click at the start of a note when LFO 1 moves the volume; a rare restart with CHORUS, PING-PONG and PLATE all playing is fixed.

## Compatibility
- Patches that use a removed effect (SPRING, SHIMMER, RESONATOR, RANDOM, OCTAVE UP) play the closest remaining one.
- Your own patches saved with 0.2.1 that use DIRT DRY are not converted: they keep the number, so they sound cleaner than before.
- Matrix slots 9 to 12 are empty in older patches.

## Known
- The button lights can dim while a key is held.

## Changed in 0.2.1
- L/RRY keeps its own settings, apart from DUELL's: after DUELL it starts in ORANGE with its own defaults, stars and MIDI map.
- Updating from 0.2.0 starts the settings fresh once (colour, MENU settings, favourite stars, MIDI map) and the first-start guide shows. Your patches stay. A settings backup made in the editor can be restored.

## New in 0.2.0
- **Filter routings:** 9 routings for the 2 filters and 2 dirt stages.
- **BBD CHORUS:** the analog bucket-brigade chorus from DUELL.
- **Effects as a chain:** BBD CHORUS, then DELAY, then REVERB, each with its own MIX.
- **ANALOG DRIFT and ANALOG WARMTH:** an analog feel for the digital sounds.
- **Refined web editor:** cleaner interface, one page for sound design.
- **Refined UI.**
- **Screen reader:** the unit speaks over USB with a reader page, and the emulator speaks too.

## Changed in 0.2.0
- Leaving L/RRY works again: back to the official firmware or to DUELL, right from the installer (#1, #2, #3). Thanks to Suerivren, remixcerdo and kononov190280-bit for reporting it.
- TEMPO sits with the sequencer; one swing (TEMPO's).
- One patch order.
- ARP SEQUENCE DIRECTION (forward, reverse, ping-pong, random); ARP TARGET can play NOISE, SUB and RING.
- FILTER ENV DEST: MULTI CUTOFF, TWIN CUTOFF, PITCH or TIMBRE, plus SUB BAL.
- The MORPH value shows in the middle of the rings; the MORPH page's CUTOFF covers the full range.
- Knob moves, MORPH and chords play more cleanly; a chord no longer loses notes.

# L/RRY 0.1.0 beta

The first public beta of L/RRY, a new synth for the M-VAVE FM-1.

**Try it first in your browser:** <https://oscillr.github.io/LRRY/emu/>  
**Best with headphones:** L/RRY lives in stereo.  
**Install:** <https://oscillr.github.io/LRRY/install/> (Chrome or Edge, USB, back up first)

> **A personal note.** L/RRY started before the FM-1 got popular, as my own synth on a Teensy. I designed it for myself, not modeled on any other synth I know, and then ported it to the FM-1. Now I'm happy to share it with the community.

## What it is
- **A stereo voice.** Two oscillators with eight models each, a sub, noise and ring modulation, two filters and two dirt stages, and every one of them has its own pan.
- **Two filters.** The MULTI FILTER (LP, BP, HP, NOTCH) and the TWIN FILTER (LP, BP, HP, NOTCH, LADDER, COMB), in SERIES or PARALLEL, each source with its own balance between them.
- **Two dirt stages.** SOFT, HARD, FOLD, FUZZ and CRUSH, each with its own pan.
- **MORPH.** One fader glides between End A and a rolled End B. The ALGORITHM knob moves it on every page.
- **Movement everywhere.** AMP ENV, ENV 2, the CYCLE envelope, two LFOs and an 8-slot matrix that reaches every pan.
- **Effects.** Stereo chorus, delay with four modes, six reverbs. SENDS OFF gives their voices back.
- **Both cores play.** The screen always shows the real number of voices.
- **128 patches.**

## Beta
This is a beta: tell us what you find on the [issues page](https://github.com/oscillr/LRRY/issues). Saves may change before 1.0.

## Files
- `lrry-0.1.0-beta.fwsc`, the firmware package
- `SHA256SUMS`
