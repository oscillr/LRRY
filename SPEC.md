# L/RRY 1.0: pages and controls

Every page of the unit, by the button that opens it. Each page has four cards, one per knob (K1 to K4). Pages marked *(hidden)* appear only when they can do something.

## The sound path

```
OSC 1, OSC 2, SUB OSC, NOISE, RING ──BUS A / B──► MULTI FILTER, TWIN FILTER, DIRT A, DIRT B in one of 9 filter routings ──► AMP
──► CHORUS ──► DELAY ──► REVERB (each with its own MIX) ──► WIDTH, BASS MONO ──► FILTER SWEEP
```

Every source and every stage has its own pan. The voice is stereo from the first stage to the last, and so are the effects: a sound keeps its place left or right through CHORUS, DELAY and REVERB.

The SUB OSC has a third bus, **C**: the clean bus, after both filters and both dirt stages.

## EDIT: sources, filters and dirt

| Page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| **OSC 1** | MODEL | model control 1 | model control 2 | model control 3 |
| **OSC 2** | MODEL | model control 1 | model control 2 | model control 3 |
| **TUNING** | OSC 1 COARSE | OSC 1 FINE | OSC 2 COARSE | OSC 2 FINE |
| **SUB + NOISE** | SUB WAVE (SINE, TRI, SQUARE, PULSE) | SUB OCTAVE (-2, -1, 0) | NOISE TYPE (WHITE, PINK, BROWN) | |
| **MULTI FILTER 1/2** | CUTOFF | RES | MODE (LP, BP, HP and every blend between) | SLOPE (12 or 24 dB) |
| **MULTI FILTER 2/2** | KEY TRACK | FILTER ENV DEPTH | LFO 1 DEPTH | PAN |
| **TWIN FILTER** | TYPE (OFF, LP, BP, HP, NOTCH, LADDER, COMB) | LINK | CUTOFF (with LINK: offset from the MULTI FILTER; on COMB: tune) | RES |
| **TWIN CUTOFF MOD** *(hidden with TWIN OFF)* | KEY TRACK | FILTER ENV DEPTH | LFO 1 DEPTH | LFO 2 DEPTH |
| **DIRT A** | TYPE (OFF, SOFT, HARD, FOLD, FUZZ, CRUSH) | DRIVE (on CRUSH: bit depth) | LEVEL | PAN |
| **DIRT B** | TYPE | DRIVE | LEVEL | PAN |

### The oscillator models

| MODEL | Control 1 | Control 2 | Control 3 |
|---|---|---|---|
| SAW, TRI, SINE | | | |
| PULSE | width, 5 to 95 % | | |
| SYNC | slave ratio, 1 to 8 | | |
| SUPER | detune | saws, 1 to 7 | spread of the outer saws |
| FM | ratio | index | |
| WAVEFOLD | fold amount | | |

RING is OSC 1 x OSC 2.

## FX: the effects chain

| Page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| **CHORUS** (BBD) | RATE | DEPTH | HISS | MIX |
| **DELAY 1/2** | MODE (DIGITAL, PING-PONG) | TIME | FDBK | COLOR |
| **DELAY 2/2** | SPREAD (PING-PONG) | MOD RATE | MOD DEPTH | MIX |
| **REVERB 1/2** | TYPE (ROOM, HALL, PLATE) | SIZE | DAMPING | LOW CUT |
| **REVERB 2/2** | MIX | | | |

CHORUS, then DELAY, then REVERB, in that order, each with its own MIX. All three are true stereo. In PING-PONG the first echo starts on the sound's own side; SPREAD sets how far left and right the echoes go.

## ENV: envelopes

| Page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| **AMP ENV** | ATTACK | DECAY | SUSTAIN | RELEASE |
| **AMP ENV DEST** | PITCH | OSC 1+2 TIMBRE | DIRT B DRIVE | SYNC |
| **FILTER ENV** | ATTACK | DECAY | SUSTAIN | RELEASE |
| **FILTER ENV DEST** | MULTI CUTOFF | TWIN CUTOFF | PITCH | OSC 1+2 TIMBRE |
| **CYCLE ENV 1/2** | MODE (LOOP, ONCE) | SYNC | RISE | FALL |
| **CYCLE ENV 2/2** | CURVE | TWIN CUTOFF | OSC 1 PAN | PITCH |
| **MATRIX** | slot (scrolls through all 12) | SOURCE | DESTINATION | AMOUNT |

## LFO

| Page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| **LFO 1** | WAVE (SINE, TRI, SAW, SQUARE, S&H) | RATE | SYNC | FADE |
| **LFO 1 TRIG** | TRIGGER (FIRST NOTE, FREE RUNNING) | PHASE | POLARITY | LEVEL |
| **LFO 1 DEST** | PITCH | MULTI CUTOFF | OSC 1+2 TIMBRE | AMP |
| **LFO 2**, **LFO 2 TRIG** | as LFO 1 | | | |
| **LFO 2 DEST** | TWIN CUTOFF | TWIN RES | MULTI FILTER PAN | ROUTING BLEND |
| **MATRIX** | the same matrix as under ENV | | | |

### The matrix
12 slots. **Sources:** LFO 1, LFO 2, AMP ENV, FILTER ENV, CYCLE, VELOCITY, KEY TRACK, RANDOM, S&H, SMOOTH RANDOM, MORPH, MOD WHEEL, AFTERTOUCH, EXPRESSION, BREATH, FOOT, PITCH BEND, SUSTAIN PEDAL. **Destinations** include pitch, both cutoffs and resonances, the level, pan and bus of every source, the dirt stages, the effects' mixes, DELAY FEEDBACK, the LFOs, the envelopes, ANALOG DRIFT and ANALOG WARMTH.

## SCL: scales and chords

| Page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| **SCALE** | SCALE | ROOT | | |
| **CHORD** | TYPE (OFF, DIA3, DIA7, MAJ, MIN, DOM7, MAJ7, MIN7, SUS4, POW) | VOICING (CLOSE, OPEN, INV1, INV2, +OCT) | STRUM | |

## ARP

| Page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| **ARP 1/3** | MODE | HOLD | ORDER | OCT |
| **ARP 2/3** | RATE | GATE | CHANCE | |
| **ARP 3/3** | TARGET (ALL, OSC 1, OSC 2, NOISE, SUB, RING) | DIRECTION (FORWARD, REVERSE, PING PONG, RANDOM) | | |

## SEQ

| Page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| **SEQUENCER** | STEP | NOTE | TIME | FLAG |
| **TEMPO** | CLOCK (INT, USB, TRS, AUTO) | TEMPO | TAP | SWING |

A pattern follows the patch's TRANSPOSE, as the keys and MIDI do.

**SEQUENCER HELP** (the symbols in words), **PARAMETER LOCKS** (every lock, chance and ratchet as one list).

## HOME: MORPH and MACRO

| Page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| **MORPH** | FILTER SWEEP | ROLL | UNDO | AMOUNT |
| **MACRO** (press HOME again) | WIDTH | RES DRIVE | PAN | FILTER SWEEP |

FILTER SWEEP is a performance filter, not saved with the patch. It moves the MULTI FILTER and TWIN FILTER cutoffs (the TWIN cutoff stays put with LINK on or on COMB) and adds a third filter on the whole sound: darker to the left, thinner to the right. It goes back to the middle with every new patch.

**MACRO**: you choose what each knob does, in SETTINGS > MORPH > MACRO KNOB 1 to 4. The table shows what a new unit has. A knob holds a macro (WIDTH, RES DRIVE, PAN, FILTER SWEEP, OSC MIX, MOVEMENT) or any parameter. A macro moves many values of the patch at once, from -100 to +100 %; it goes back to the middle with every new patch and is not saved with it. A parameter works as on its own page, and is saved with the patch. The unit keeps your choice of knobs.

OCT- held and a knob turned puts that card back on its default, on every page.

The ALGORITHM knob moves the morph on every page. SETTINGS > PLAYING > ALGORITHM KNOB can give it MORPH AMOUNT or any matrix destination instead.

## GLO: routing, mixer and voice

| Page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| **ROUTING** | ROUTING (DRIVE IN, SANDWICH, CROSS, LANES, FLT>DIRT, CHAIN, 3+1, 3>FLT, FOUR) | BLEND | ANALOG DRIFT | ANALOG WARMTH |
| **MIXER: OSC 1**, **OSC 2**, **NOISE**, **RING** | LEVEL | PAN | BUS (A, both, B) | |
| **MIXER: SUB OSC** | LEVEL | PAN | BUS (A, B, C, with blends between) | |
| **MIXER: DIRT A**, **DIRT B** | LEVEL | PAN | DRY (0 only the dirt, 100 % only the clean sound) | |
| **MIXER: FILTER + STEREO** | MULTI FILTER PAN | TWIN FILTER PAN | WIDTH | BASS MONO |
| **VOICE 1/2** | MODE (POLY, MONO, LEGATO) | PRIORITY | DETUNE | TRANSPOSE |
| **VOICE 2/2** | GLIDE MODE | GLIDE | PATCH LEVEL | BASS GUARD (ON, OFF) |

The mixer pages hold the patch's own values, so the morph moves them. BASS GUARD is saved with the patch and the morph does not move it: it keeps the low end under a resonant LADDER and a COMB in the TWIN FILTER, and under DIRT FOLD.

## SETTINGS (hold HOME)

**PLAYING**: KEY VELOCITY, AFTERTOUCH, ALGORITHM KNOB, TUNE. **RECORDING**: CLICK, CLICK LEVEL, COUNT-IN, STEP KEYS, STEP PREVIEW. **MORPH**: SMART, ARP and PITCH set how ROLL makes a new end, MACRO KNOB 1 to 4 what the MACRO page holds (KNOB 1 picks the page, KNOB 2 what is on it). **MODULES**: ARP, SEQ and EFFECTS on or off. **MIDI**: the channel, MIDI IN, MIDI LEARN. **SYSTEM**: the look, the feel of the knobs and buttons, ABOUT, ERASE DATA.

## SAVE

**PATCHES**: one list of the 128 patches, SAVE opens the save window. **PATTERNS**: load and save the 32 sequencer patterns. **TOOLS**: clear the sequence, start from an init sound, put every slot back to the unit's own patch.

## Voices

Both cores play voices; every new note goes to the freer core. The number on the HOME screen is always what really plays. It follows the sound as it plays, with MORPH where it stands. When more keys are held than it shows, a voice fades out instead of crackling. Effects cost voices; SETTINGS > MODULES > EFFECTS OFF gives them back. An effect at MIX 0 or bypassed gives its voices back by itself once its tail has died away.

## Effects and their cost

CHORUS, DELAY and REVERB run as a chain after the voice, each with its own MIX. The CHORUS costs voices only while a patch sends to it. PING-PONG costs a little more than DIGITAL, and the ROOM and PLATE reverbs a little more than HALL. At MIX 0 or bypassed, DELAY and REVERB rest once their tail has died away and give their voices back.
