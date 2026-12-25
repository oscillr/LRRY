# L/RRY

**Stereo-Field Morphing Synthesizer**  
**by OSCILL/R**

**Every voice is a stereo field.** L/RRY is free, open-source firmware (GPL-3.0) for the M-VAVE FM-1. Each note gets five sources (two oscillators, a sub, noise and ring modulation), two filters and two stereo dirt stages in 9 filter routings, and every one of them has its own place left and right. Modulate the pans and the sound moves around you. A morph glides between two versions of every sound. This is **L/RRY 0.3.3 beta**.

**Try it in your browser, no FM-1 needed:** <https://oscillr.github.io/LRRY/emu/>

[Support OSCILL/R on Patreon](https://www.patreon.com/oscillr)

**Cheat sheet:** <https://oscillr.github.io/LRRY/cheatsheet/> · **Launch deck (PDF):** [docs/lrry-launch-deck.pdf](docs/lrry-launch-deck.pdf)

**Best with headphones:** L/RRY lives in stereo, and the sound moves around you.

> **A personal note.** L/RRY started before the FM-1 got popular, as my own synth on a Teensy. I designed it for myself, not modeled on any other synth I know, and then ported it to the FM-1. Now I'm happy to share it with the community.

<p align="left"><img src="docs/lrry-deck.png" alt="L/RRY" width="720"></p>

> **This is a beta.** L/RRY works and plays clean on the author's unit, but it is new. Expect rough edges and tell us what you find. Until version 1.0 the way patches and settings are saved may change, and a backup made with one version may not restore in the next.

> **Install at your own risk.** L/RRY has run on **one FM-1, the author's**. The way back to the official firmware (V15) is the same as for DUELL and has worked for the author. The FM-1 has a single copy of its firmware and no known rollback. Back up first. No warranty. L/RRY is not affiliated with M-VAVE.

## Install and update

1. Use **Chrome or Edge** on a computer (the installer needs WebMIDI with SysEx), a **data** USB cable straight into the computer (no hub), and an FM-1.
2. Open the installer page: <https://oscillr.github.io/LRRY/install/>. Save a backup, press Install, wait for Done, then switch the unit off and on once.
3. Do not unplug while the firmware is written. If the screen stays dark the write may still be running: wait for the installer to say Done.
4. Going back: the installer's **Return to official firmware** (it shows whether your FM-1 takes V15 or V16), **Install DUELL**, or M-VAVE's own updater.

The package is `lrry-0.3.3-beta.fwsc` (compare its SHA-256 with `SHA256SUMS` on the release page).

## What is in it

### The stereo voice
Every note plays through the whole chain below, in stereo.

| Stage | What it does |
|---|---|
| **OSC 1, OSC 2** | Eight models each: SAW, TRI, SINE, PULSE, SYNC, SUPER (up to seven saws with detune and spread), FM and WAVEFOLD. COARSE, FINE and up to three model controls. |
| **SUB OSC** | SINE, TRI, SQUARE or PULSE, an octave or two down, its own level and pan. Its BUS goes from A through B to C, with blends in between; C is the clean bus, around both filters and both dirt stages, so the sub bass stays clean. |
| **NOISE, RING** | White, pink or brown noise, and OSC 1 x OSC 2 ring modulation. |
| **Every other source** | Its own LEVEL, PAN and BUS (A, both or B: which side of the filter routing it feeds). |
| **MULTI FILTER** | LP, BP, HP or NOTCH, 12 or 24 dB, key tracking, envelope and LFO depth, its own pan. |
| **TWIN FILTER** | OFF, LP, BP, HP, NOTCH, LADDER or COMB, its own cutoff or LINK to the MULTI FILTER, its own pan. |
| **DIRT A, DIRT B** | Stereo SOFT, HARD, FOLD, FUZZ or CRUSH, each with DRIVE, LEVEL, DRY (a true wet / dry: 0 is only the dirt, 100 % only the clean sound) and its own pan. |
| **Filter routings** | 9 routings for the 2 filters and 2 dirt stages: in series, side by side, or in two lanes, A and B. |
| **ANALOG DRIFT, ANALOG WARMTH** | An analog feel for the digital sounds. |

### Movement
- **AMP ENV**, **ENV 2** and the **CYCLE** envelope (it can loop and run as a modulation source).
- **LFO 1** and **LFO 2**, free or synced to the tempo, with their own trigger and fade.
- A **12-slot modulation matrix** that can reach every pan, the SUB OSC's bus, the model controls, both filters, both dirt stages, ANALOG DRIFT and ANALOG WARMTH. PITCH BEND and the SUSTAIN pedal are sources too.
- **MORPH**: glide between two versions of the same patch with one fader. End A is the sound; End B is rolled from it by a smart randomizer (ROLL, UNDO, AMOUNT). The MORPH page's FILTER SWEEP is a performance filter, not saved with the patch: it sweeps both cutoffs and adds a third filter on the whole sound. The ALGORITHM knob moves the morph on every page (SETTINGS > PLAYING > ALGORITHM KNOB picks what it turns).

### Playing
POLY, MONO and LEGATO, glide, BASS GUARD (it keeps the low end under a resonant LADDER filter, a COMB filter and DIRT FOLD), an arpeggiator, chords with STRUM, scales, and the 64-step sequencer with parameter locks. Key velocity and aftertouch.

### Effects
A chain of true stereo effects: the **BBD CHORUS** (the analog bucket-brigade chorus from DUELL), a **DELAY** with two modes (DIGITAL, PING-PONG) and three **REVERB** types (ROOM, HALL, PLATE), each with its own MIX. A sound keeps its place left or right through all three. **WIDTH** and **BASS MONO** shape the whole stereo picture (GLO > MIXER: FILTER + STEREO).

Effects cost voices. An effect at MIX 0 or bypassed rests and gives its voices back. **SETTINGS > MODULES > EFFECTS OFF** switches them all off.

### Voices
Both cores of the FM-1 play voices. The number on the screen is always what really plays, and it never promises more than you hear.

### Patches
**128 patches**: 32 FX, 22 PAD, 21 LEAD, 18 BASS, 18 KEYS, 8 ARP, 5 PLUCK, 4 PERC. Every one uses both filters, both dirt stages and moving pans. Save your own into any of the 128 slots.

### Editor
A refined web editor, with one page for sound design, and the patch librarian: <https://oscillr.github.io/LRRY/editor/> (Chrome or Edge, USB).

### Big screen
L/RRY works with **FM-1 Live** and **FM-1 Big Screen**: the unit's screen, its lights and its panel on your computer, over USB.

## Known limits in the beta
- One part. L/RRY puts everything into one stereo voice instead of DUELL's two parts.
- Panning every stage hard to opposite sides in a chained routing can cancel the sound. That is the pan law doing what it says.
- When too many keys are held for the voices on screen, a voice fades out instead of crackling.

## Read more

| I want to... | Read |
|---|---|
| See every page and control | [SPEC.md](SPEC.md) |
| See what changed | [CHANGELOG.md](CHANGELOG.md), [RELEASE_NOTES.md](RELEASE_NOTES.md) |
| Report a bug | the [issues page](https://github.com/oscillr/LRRY/issues) |

## Credits and licence

L/RRY's sound engine is OSCILL/R's own design, first built as a Teensy synthesizer and ported to the FM-1. The device code around it (screen, storage, MIDI, sequencer, update) started from Felucca by Leo Kuroshita (@kurogedelic), Hügelton Instruments: <https://github.com/hugelton/Felucca> (GPL-3.0). Those files keep Felucca's copyright notice, changed for L/RRY.

Every other part and its licence is listed in [CREDITS.md](CREDITS.md). L/RRY is licensed under the **GPL-3.0-only** ([LICENSE](LICENSE)). The L/RRY logo and artwork are the work of OSCILL/R and are not part of the GPL licence. L/RRY is an independent project and is not affiliated with M-VAVE.
