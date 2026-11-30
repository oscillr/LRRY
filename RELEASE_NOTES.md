# L/RRY 0.2.1 beta

**Try it first in your browser:** <https://oscillr.github.io/LRRY/emu/>  
**Best with headphones:** L/RRY lives in stereo.  
**Install:** <https://oscillr.github.io/LRRY/install/> (Chrome or Edge, USB, back up first)

> **A personal note.** L/RRY started before the FM-1 got popular, as my own synth on a Teensy. I designed it for myself, not modeled on any other synth I know, and then ported it to the FM-1. Now I'm happy to share it with the community.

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

## Known
- The button lights can dim while a key is held.
- An occasional click on BLIND PLANET after the release and on IRIS SCAN as the knobs start.
- A few sounds are still quieter than the rest.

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
