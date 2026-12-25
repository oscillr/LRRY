// SPDX-License-Identifier: GPL-3.0-only
import { L, ID, X, XW_BASE, dlyMode, twinComb, oscControlName } from "./layout.js";

export const PART = {
  0: ["LEVEL", "The part's volume in the mix (the MIXER block; the unit's GLO > MIXER). Not part of the patch: a sound load keeps it."],
  1: ["ATTACK", "Time from the key press to full level."],
  2: ["DECAY", "Time from full level down to the sustain level."],
  3: ["SUSTAIN", "Level held while the key is down."],
  4: ["RELEASE", "Time to fade out after the key is let go."],
  5: ["MULTI CUTOFF", "How far the AMP ENV moves the filter cutoff (negative closes it). Not shown in the editor (the FILTER ENV does this job)."],
  6: ["PITCH DEPTH", "How far the AMP ENV moves the pitch."],
  7: ["TIMBRE DEPTH", "How far the AMP ENV moves the TIMBRE."],
  9: ["RATE", "Speed of LFO 1 (hidden while TEMPO SYNC is on)."],
  10: ["WAVEFORM", "Shape of LFO 1."],
  11: ["PHASE", "Where in its cycle LFO 1 starts when it is restarted by a note."],
  12: ["FADE IN", "Time for LFO 1 to reach its full depth after a note starts."],
  13: ["PITCH DEPTH", "How far LFO 1 moves the pitch (vibrato)."],
  14: ["LFO 1 DEPTH", "How far LFO 1 moves the filter cutoff."],
  15: ["TIMBRE DEPTH", "How far LFO 1 moves the TIMBRE."],
  16: ["AMP DEPTH", "How far LFO 1 moves the volume (tremolo)."],
  17: ["MODE", "Arpeggiator pattern. OFF plays the keys as they are; SEQUENCE plays the step pattern as offsets of the held keys."],
  18: ["RATE", "Arpeggiator speed as a note value of the tempo."],
  19: ["OCTAVES", "How many octaves the arpeggio covers."],
  20: ["GATE", "Length of each arpeggio note."],
  21: ["SWING", "Delays every second arpeggio note."],
  22: ["CHANCE", "Chance that each arpeggio note plays."],
  23: ["HOLD", "Latch: ARP keeps the arpeggio running after the keys are let go; ALL also holds the keys with the arpeggiator off."],
  24: ["NOTE ORDER", "Order of the held notes: by pitch or as they were played."],
  25: ["RESONANCE", "TWIN FILTER: emphasis at its cutoff. On COMB it is FEEDBACK: how long the comb rings (negative values ring with the odd harmonics)."],
  26: ["DRIVE", "How hard DIRT A overloads the sound (BITS on CRUSH)."],
  27: ["KEY TRACK", "How much the multimode filter cutoff follows the played note (+100 %: one octave per octave)."],
  28: ["TRANSPOSE", "Shifts the keys of this patch in semitones (-24 to +24). Stored with the patch, so a bass patch can sit two octaves lower every time it is loaded."],
  29: ["LENGTH", "Number of steps the pattern plays (1 to 64)."],
  30: ["DIVISION", "Length of one step as a note value of the tempo."],
  31: ["SWING", "Delays every second step of the pattern."],
  32: ["GATE", "Length of each step's note."],
  34: ["CHORUS", "How much of the part goes to the chorus (shared)."],
  35: ["DELAY", "How much of the part goes to the delay (shared)."],
  36: ["REVERB", "How much of the part goes to the reverb (shared)."],
  37: ["MODE", "POLY plays chords; MONO one note, every note restarts the ENV; LEGATO one note, held notes glide without a restart."],
  38: ["GLIDE", "Time or speed of the slide from one note's pitch to the next. 0 is off."],
  39: ["PAN", "Position of the part between left and right (the MIXER block). Not part of the patch."],
  40: ["MUTE", "Silences the sound (on the unit: hold GLO, press OCT-). Not part of the patch."],
  41: ["GLIDE TYPE", "RATE: the same speed for every interval (wide jumps take longer). TIME: the same time for every interval."],
  42: ["PRIORITY", "Which held key sounds when one note plays at a time: the LAST pressed, the LOWEST or the HIGHEST."],
  43: ["TYPE", "TWIN FILTER's type: OFF leaves the sound as MULTI FILTER makes it; LOW-PASS, BAND-PASS, HIGH-PASS and NOTCH are the plain types, LADDER a 24 dB low-pass, COMB a row of peaks tuned to the note."],
  44: ["UNISON DETUNE", "How far the unison voices are detuned against each other."],
  45: ["CUTOFF", "Cutoff of the multimode filter (16 kHz with LOW-PASS is fully open: the filter is bypassed)."],
  46: ["RESONANCE", "Emphasis at the cutoff."],
  47: ["MODE", "Low-pass, band-pass, high-pass and every blend between."],
  48: ["SLOPE", "Steepness of the filter: 12 or 24 dB per octave."],
  73: ["ATTACK", "FILTER ENV: time to full level."],
  74: ["DECAY", "FILTER ENV: time down to the sustain level."],
  75: ["SUSTAIN", "FILTER ENV: level held while the key is down."],
  76: ["RELEASE", "FILTER ENV: time back to zero after the key is let go."],
  77: ["RATE", "Speed of LFO 2 (hidden while TEMPO SYNC is on)."],
  78: ["WAVEFORM", "Shape of LFO 2."],
  79: ["PHASE", "Where in its cycle LFO 2 starts when a note restarts it."],
  80: ["FADE IN", "Time for LFO 2 to reach its full depth."],
  81: ["TYPE", "The chord one key plays."],
  82: ["VOICING", "How the chord's notes are spread."],
  83: ["TEMPO SYNC", "LFO 2's speed as a note value of the tempo; OFF uses RATE."],
  84: ["TRIGGER", "FIRST NOTE restarts LFO 2 at its start phase when a note starts while no other key is held (not on notes played legato, not on later arpeggio steps); FREE RUNNING never restarts it."],
  85: ["POLARITY", "BIPOLAR swings both ways around the setting; UNIPOLAR only upwards."],
  86: ["TARGET", "What the arpeggiator plays. ALL: the classic arp. OSC 1, OSC 2, SUB: that one plays the arp's notes. NOISE, RING: that one plays the arp's rhythm. The rest stays on the held note."],
  87: ["DIRECTION", "The order the arpeggiator's SEQUENCE mode plays the pattern's steps in. FORWARD: first to last. REVERSE: last to first. PING PONG: there and back, the end steps once. RANDOM: any step each time. Stored with the patch's pattern."],
  91: ["TEMPO SYNC", "LFO 1's speed as a note value of the tempo; OFF uses RATE."],
  92: ["TRIGGER", "FIRST NOTE restarts LFO 1 at its start phase when a note starts while no other key is held (not on notes played legato, not on later arpeggio steps); FREE RUNNING never restarts it."],
  93: ["POLARITY", "BIPOLAR swings both ways around the setting; UNIPOLAR only upwards."],
  94: ["QUANTIZE", "Live recording snaps notes to the steps."],
  96: ["DRY", "A wet / dry blend for DIRT A: 0 is only the dirt, 100 is only the clean sound that enters it, in between a blend of the two. DIRT A's PAN moves the dirt only, the clean part keeps its stereo."],
  97: ["DRY", "A wet / dry blend for DIRT B: 0 is only the dirt, 100 is only the clean sound that enters it, in between a blend of the two. DIRT B's PAN moves the dirt only, the clean part keeps its stereo."],
  98: ["ANALOG DRIFT", "Each voice gets its own slightly different tuning, filter cutoff and envelope times, and its tuning wanders slowly, like the voice cards of an old analog polysynth. 0 keeps every voice exactly the same."],
  99: ["ANALOG WARMTH", "An analog stage on the whole sound: a little more low end, a soft saturation with even harmonics and a gentle top roll-off. Each patch keeps its own amount. 0 leaves the sound as it is."],
  100: ["BASS GUARD", "Keeps the bass when the filter or the dirt would take it away: ON, a resonant TWIN LADDER, a negative TWIN COMB and DIRT FOLD keep the low end of the note at any resonance or drive (the missing bass is added back; nothing is compressed, the resonance peak stays as it is). OFF: they thin the bass as a classic ladder filter does. Saved with the patch; ON in the LEAD and BASS patches."],
  95: ["SPREAD", "Spreads the voices left and right around PAN (POLY only)."],
  101: ["BLEND", "The mix of the two filters: the centre is BOTH, the left end MULTI FILTER alone, the right end TWIN FILTER alone; in between the name and how far from BOTH."],
  102: ["TEMPO SYNC", "ON: attack, decay and release of both ENVs (amp and filter) are note values of the tempo."],
  106: ["CUTOFF", "TWIN FILTER's cutoff. With LINK on it is OFFSET: how many whole semitones above or below MULTI FILTER's cutoff it sits (-36 to +36, three octaves). On COMB it is TUNE: semitones around the played note."],
  109: ["PATCH LEVEL", "The sound's own loudness, saved with the patch (the mixer's LEVEL is the player's)."],
  114: ["FILTER ENV DEPTH", "How far the FILTER ENV moves the cutoff."],
  115: ["TIMBRE DEPTH", "How far the FILTER ENV moves the TIMBRE."],
};
for (let k = 0; k < 8; k++) {
  const b = 49 + 3 * k;
  PART[b] = [`SOURCE ${k + 1}`, "What moves the destination (an LFO, an ENV, velocity, a controller ...)."];
  PART[b + 1] = [`DESTINATION ${k + 1}`, "What the source moves."];
  PART[b + 2] = [`AMOUNT ${k + 1}`, "How far, and which way, the source moves the destination."];
}
export const XPART = {
  0: ["ROUTING", "How MULTI FILTER, TWIN FILTER, DIRT A and DIRT B are wired. DRIVE IN: each lane drives, then filters (smooth). SANDWICH: DIRT A and MULTI, then TWIN and DIRT B on both. CROSS: one lane drives into MULTI, the other filters into DIRT B. LANES: each filter then its DIRT. FILTERS, THEN DIRT: both filters, then both DIRT units. CHAIN: all four in a row. THREE + ONE: MULTI on A beside DIRT A into TWIN on both, then DIRT B. THREE INTO FILTER: both DIRT units and a MULTI lane, into TWIN. FOUR WIDE: both sources into two lanes side by side, DIRT A into MULTI and DIRT B into TWIN."],
  1: ["LINK", "ON: TWIN FILTER's cutoff follows MULTI FILTER's, OFFSET is the distance between them. OFF: TWIN FILTER has its own CUTOFF."],
  2: ["KEY TRACK", "How much TWIN FILTER's cutoff follows the played note (+100 %: one octave per octave)."],
  3: ["FILTER ENV DEPTH", "How far the FILTER ENV moves TWIN FILTER's cutoff (on COMB its tuning)."],
  4: ["LFO 1 DEPTH", "How far LFO 1 moves TWIN FILTER's cutoff (on COMB its tuning)."],
  5: ["LFO 2 DEPTH", "How far LFO 2 moves TWIN FILTER's cutoff (on COMB its tuning)."],
  6: ["LEVEL", "Volume of the sub OSC. 0 switches it off."],
  7: ["OCTAVE", "How many octaves below the played note the sub OSC sounds."],
  8: ["WAVE", "Wave of the sub OSC."],
  9: ["BUS", "Where the sub goes. Left end A: MULTI FILTER's bus. Middle B: TWIN FILTER's bus. Right end C: the clean bus, after every filter and DIRT unit. In between, a blend of the two buses on either side."],
  10: ["MODE", "LOOP: the CYCLE ENV rises and falls again and again while the key is held. ONCE: one rise and fall per note."],
  11: ["RISE", "Time for the CYCLE ENV to rise (a note value with SYNC on)."],
  12: ["FALL", "Time for the CYCLE ENV to fall (a note value with SYNC on)."],
  13: ["CURVE", "Shape of the rise and fall: negative bends one way, positive the other, 0 is straight."],
  14: ["SYNC", "ON: RISE and FALL are note values of the tempo."],
  15: ["DIRT B DRIVE", "How far the AMP ENV moves DIRT B's DRIVE."],
  16: ["ROUTING BLEND", "How far the FILTER ENV moves ROUTING BLEND (the mix of the two filters)."],
  17: ["DIRT A DRIVE", "How far the FILTER ENV moves DIRT A's DRIVE."],
  18: ["MULTI RES", "How far the FILTER ENV moves MULTI FILTER's resonance."],
  19: ["TWIN CUTOFF", "How far the CYCLE ENV moves TWIN FILTER's cutoff."],
  20: ["OSC 1 PAN", "How far the CYCLE ENV moves OSC 1's pan."],
  21: ["PITCH", "How far the CYCLE ENV moves the pitch."],
  22: ["TWIN RES", "How far LFO 2 moves TWIN FILTER's resonance."],
  23: ["MULTI FILTER PAN", "How far LFO 2 moves MULTI FILTER's PAN."],
  24: ["ROUTING BLEND", "How far LFO 2 moves ROUTING BLEND (the mix of the two filters)."],
  25: ["LEVEL", "The master depth of LFO 1: it scales every amount LFO 1 sends. 100 % is LFO 1 as it always was."],
  26: ["LEVEL", "The master depth of LFO 2: it scales every amount LFO 2 sends. 100 % is LFO 2 as it always was."],
  27: ["STRUM", "The time between the notes of a chord one key plays: they start one after the other, lowest first. OFF: all at once. Saved with the patch."],
  28: ["MODEL", "The wave of OSC 1: SAW, TRIANGLE, SINE, PULSE, SYNC, SUPERSAW, FM or WAVEFOLD. The controls beside it follow the MODEL."],
  29: ["COARSE", "OSC 1's pitch in semitones."],
  30: ["FINE", "OSC 1's pitch in cents."],
  31: ["LEVEL", "Volume of OSC 1 in the mix."],
  32: ["PAN", "Where OSC 1 sits between left and right."],
  33: ["BUS", "How OSC 1 is shared between MULTI FILTER and TWIN FILTER."],
  34: ["P1", "The first control of OSC 1's MODEL."],
  35: ["P2", "The second control of OSC 1's MODEL."],
  36: ["P3", "The third control of OSC 1's MODEL."],
  37: ["MODEL", "The wave of OSC 2: SAW, TRIANGLE, SINE, PULSE, SYNC, SUPERSAW, FM or WAVEFOLD. The controls beside it follow the MODEL."],
  38: ["COARSE", "OSC 2's pitch in semitones."],
  39: ["FINE", "OSC 2's pitch in cents."],
  40: ["LEVEL", "Volume of OSC 2 in the mix."],
  41: ["PAN", "Where OSC 2 sits between left and right."],
  42: ["BUS", "How OSC 2 is shared between MULTI FILTER and TWIN FILTER."],
  43: ["P1", "The first control of OSC 2's MODEL."],
  44: ["P2", "The second control of OSC 2's MODEL."],
  45: ["P3", "The third control of OSC 2's MODEL."],
  46: ["LEVEL", "Volume of the noise in the mix."],
  47: ["PAN", "Where the noise sits between left and right."],
  48: ["BUS", "How the noise is shared between MULTI FILTER and TWIN FILTER."],
  49: ["LEVEL", "Volume of the ring modulator (OSC 1 x OSC 2) in the mix."],
  50: ["PAN", "Where the ring modulator sits between left and right."],
  51: ["BUS", "How the ring modulator is shared between MULTI FILTER and TWIN FILTER."],
  52: ["PAN", "Where MULTI FILTER's output sits between left and right."],
  53: ["PAN", "Where TWIN FILTER's output sits between left and right."],
  54: ["TYPE", "DIRT A's kind of overload: SOFT, HARD, FOLD, FUZZ or CRUSH. OFF leaves it out."],
  55: ["PAN", "Where DIRT A's output sits between left and right."],
  56: ["LEVEL", "Volume of DIRT A's output."],
  57: ["TYPE", "DIRT B's kind of overload: SOFT, HARD, FOLD, FUZZ or CRUSH. OFF leaves it out."],
  58: ["DRIVE", "How hard DIRT B overloads the sound (BITS on CRUSH)."],
  59: ["PAN", "Where DIRT B's output sits between left and right."],
  60: ["LEVEL", "Volume of DIRT B's output."],
  61: ["PITCH DEPTH", "How far the FILTER ENV moves the pitch."],
  62: ["PAN", "Where the SUB sits between left and right."],
  63: ["TYPE", "The noise colour: WHITE, PINK or BROWN."],
};
export const XVALUE = { 0: { "FLT>DIRT": "FILTERS, THEN DIRT", "3+1": "THREE + ONE", "3>FLT": "THREE INTO FILTER", FOUR: "FOUR WIDE" }, 8: { TRI: "TRIANGLE" }, 28: { TRI: "TRIANGLE", SUPER: "SUPERSAW" }, 37: { TRI: "TRIANGLE", SUPER: "SUPERSAW" } };
export const TWIN_LONG = { OFFSET: "OFFSET", CUTOFF: "CUTOFF", TUNE: "TUNE", RES: "RESONANCE", FDBK: "FEEDBACK" };
export const ESYNC_LONG = { ATK: "ATTACK", DEC: "DECAY", REL: "RELEASE", ATK2: "ATTACK", DEC2: "DECAY", REL2: "RELEASE", FEATK: "ATTACK", FEDEC: "DECAY", FEREL: "RELEASE" };

export const GLOBAL = {
  0: ["TEMPO", "Tempo of the instrument (beats per minute). Hidden while an external clock leads."],
  1: ["SWING", "Swing of the whole instrument."],
  2: ["SOURCE", "Where the tempo comes from: INTERNAL, USB, TRS MIDI, or AUTO (the first that arrives)."],
  3: ["MASTER TUNE", "Pitch of A4 for the whole instrument."],
  4: ["TIME", "Delay time as a note value of the tempo."],
  5: ["FEEDBACK", "How long the repeats go on."],
  6: ["COLOR", "Tone of the repeats (darker or brighter)."],
  7: ["MIX", "Level of the delay's return."],
  8: ["SIZE", "Size of the reverb's room."],
  9: ["DAMPING", "How fast the high frequencies of the reverb die away."],
  10: ["RATE", "Speed of the chorus."],
  11: ["DEPTH", "Depth of the chorus."],
  12: ["MOD RATE", "Speed of the delay's own MOD."],
  13: ["MOD DEPTH", "Depth of the delay's own MOD."],
  14: ["MIDI IN", "OWN CHANNEL: only the CHANNEL set on the unit (SETTINGS > MIDI) plays the sound. ANY CHANNEL: every channel plays the sound."],
  15: ["MODE", "DIGITAL or PING-PONG repeats."],
  21: ["LOW CUT", "Removes the low end from the reverb's input."],
  24: ["TYPE", "The reverb's model: ROOM, HALL or PLATE."],
  25: ["SPREAD", "How far the PING-PONG repeats go left and right."],
};
export const MASTER = {
  BMONO: ["BASS MONO", "Below this frequency both channels play the same (a tight, centred bass). OFF passes the stereo as it is."],
  WIDTH: ["WIDTH", "100 % is the mix as it is; less narrows it towards mono, more widens it (only above 125 Hz)."],
  HISS: ["HISS", "The faint hiss of an old bucket-brigade chorus chip, heard only while something plays. OFF leaves the chorus clean."],
};

const WAVES = { SIN: "SINE", TRI: "TRIANGLE", SAW: "SAW", SQR: "SQUARE", "S&H": "SAMPLE AND HOLD" };
const TRIGS = { NOTE: "FIRST NOTE", FREE: "FREE RUNNING" };
const POLS = { BI: "BIPOLAR", UNI: "UNIPOLAR" };
export const VALUE_NAMES = {
  10: WAVES, 78: WAVES, 84: TRIGS, 92: TRIGS, 85: POLS, 93: POLS,
  23: { ARP: "ARP ONLY" },
  17: { DN: "DOWN", UPDN: "UP AND DOWN", RND: "RANDOM", ORD: "AS PLAYED", DNUP: "DOWN AND UP", "UP+8": "UP AND OCTAVE", CONV: "CONVERGE", DIVG: "DIVERGE", SEQ: "SEQUENCE" },
  24: { NOTE: "BY PITCH", PLAY: "AS PLAYED" },
  37: { LEG: "LEGATO", UNI: "UNISON" },
  42: { LOW: "LOWEST", HIGH: "HIGHEST" },
  43: { LP: "LOW-PASS", BP: "BAND-PASS", HP: "HIGH-PASS" },
  48: { "12dB": "12 dB", "24dB": "24 dB" },
  81: { DIA3: "DIATONIC 3", DIA7: "DIATONIC 7TH", MAJ: "MAJOR", MIN: "MINOR", DOM7: "DOMINANT 7TH", MAJ7: "MAJOR 7TH", MIN7: "MINOR 7TH", SUS4: "SUSPENDED 4TH", POW: "POWER CHORD" },
  82: { INV1: "FIRST INVERSION", INV2: "SECOND INVERSION", "+OCT": "BASS NOTE" },
  105: { LIN: "LINEAR", EXP: "EXPONENTIAL" },
  111: { PART: "OTHER PART", MIDI: "MIDI NOTE", PUMP: "TEMPO PUMP" },
  src: { LFO1: "LFO 1", AENV: "AMP ENV", VEL: "VELOCITY", KEY: "KEY TRACK", RAND: "RANDOM", MODW: "MOD WHEEL", AT: "AFTERTOUCH", EXPR: "EXPRESSION", "S&H": "SAMPLE AND HOLD", SLEW: "SMOOTH RANDOM", ENV2: "FILTER ENV", FENV: "FILTER ENV", LFO2: "LFO 2", MORPH: "MORPH", CYCLE: "CYCLE", BREATH: "BREATH", FOOT: "FOOT", BEND: "PITCH BEND", SUS: "SUSTAIN PEDAL" },
  dst: { PITCH: "PITCH", VIB: "LFO 1 PITCH DEPTH", O1CRS: "OSC 1 COARSE", O1FIN: "OSC 1 FINE", O2CRS: "OSC 2 COARSE", O2FIN: "OSC 2 FINE",
    CUT: "MULTI CUTOFF", FRES: "MULTI RES", FMODE: "MULTI MODE", CUT2: "TWIN CUTOFF", FRES2: "TWIN RES", FDRV: "DIRT A DRIVE", DALVL: "DIRT A LEVEL", DADRY: "DIRT A DRY", BDRV: "DIRT B DRIVE", DBLVL: "DIRT B LEVEL", DBDRY: "DIRT B DRY",
    FBLND: "ROUTING BLEND", O1BAL: "OSC 1 BUS", O2BAL: "OSC 2 BUS", NZBAL: "NOISE BUS", RGBAL: "RING BUS", "SUB OSC BUS": "SUB OSC BUS",
    AMP: "AMP LEVEL", TRIM: "PATCH LEVEL", PAN: "PATCH PAN", O1PAN: "OSC 1 PAN", O2PAN: "OSC 2 PAN", "SUB PAN": "SUB OSC PAN", DRIFT: "ANALOG DRIFT", WARMTH: "ANALOG WARMTH", NZPAN: "NOISE PAN", RGPAN: "RING PAN",
    APAN: "MULTI FILTER PAN", BPAN: "TWIN FILTER PAN", DAPAN: "DIRT A PAN", DBPAN: "DIRT B PAN",
    SHP: "OSC 1+2 TIMBRE", O1LVL: "OSC 1 LEVEL", O2LVL: "OSC 2 LEVEL", SUBLV: "SUB OSC LEVEL", NZLVL: "NOISE LEVEL", RGLVL: "RING LEVEL",
    O1P1: "OSC 1 NO CONTROL", O1P2: "OSC 1 NO CONTROL", O1P3: "OSC 1 NO CONTROL", O2P1: "OSC 2 NO CONTROL", O2P2: "OSC 2 NO CONTROL", O2P3: "OSC 2 NO CONTROL",
    AATK: "AMP ENV ATTACK", ADEC: "AMP ENV DECAY", ASUS: "AMP ENV SUSTAIN", AREL: "AMP ENV RELEASE", ATK2: "FILTER ENV ATTACK", DEC2: "FILTER ENV DECAY", SUS2: "FILTER ENV SUSTAIN", REL2: "FILTER ENV RELEASE",
    E2FLT: "FILTER ENV MULTI CUTOFF", RAT1: "LFO 1 RATE", DEP1: "LFO 1 LEVEL", RAT2: "LFO 2 RATE", DEP2: "LFO 2 LEVEL", CHO: "CHORUS MIX", DLY: "DELAY MIX", DFB: "DELAY FEEDBACK", REV: "REVERB MIX", "-": "SPARE" ,
    MFCUT: "MULTI CUTOFF", TIMBRE: "OSC 1+2 TIMBRE", PATCHLVL: "PATCH LEVEL", FEATK: "FILTER ENV ATTACK", FEDEC: "FILTER ENV DECAY", FESUS: "FILTER ENV SUSTAIN", FEREL: "FILTER ENV RELEASE", FEMFCUT: "FILTER ENV MULTI CUTOFF", O1BUS: "OSC 1 BUS", O2BUS: "OSC 2 BUS", NZBUS: "NOISE BUS", RGBUS: "RING BUS", MFRES: "MULTI RES", MFMODE: "MULTI MODE", TWCUT: "TWIN CUTOFF", TWRES: "TWIN RES", DADRV: "DIRT A DRIVE", MFPAN: "MULTI FILTER PAN", TWPAN: "TWIN FILTER PAN", DBDRV: "DIRT B DRIVE", L1RATE: "LFO 1 RATE", L1LVL: "LFO 1 LEVEL", L2RATE: "LFO 2 RATE", L2LVL: "LFO 2 LEVEL" },
  g2: { INT: "INTERNAL", TRS: "TRS MIDI" },
  g14: { "OWN CH": "OWN CHANNEL", SELECTED: "ANY CHANNEL" },
  g15: { DIGI: "DIGITAL", PING: "PING-PONG" },
};
export const SCALE_SHOWN = { CHR: "CHROMATIC", MAJ: "MAJOR", MIN: "MINOR", DOR: "DORIAN", MIX: "MIXOLYDIAN", PEN: "MAJOR PENTATONIC", MPEN: "MINOR PENTATONIC", HARM: "HARMONIC MINOR", PHRY: "PHRYGIAN", LYD: "LYDIAN", LOC: "LOCRIAN", MEL: "MELODIC MINOR", BLUES: "BLUES", WHOLE: "WHOLE TONE", DIMHW: "DIMINISHED HALF-WHOLE", DIMWH: "DIMINISHED WHOLE-HALF" };
const NOTES = { "8T": "1/8 TRIPLET", "16T": "1/16 TRIPLET", "4T": "1/4 TRIPLET", "2T": "1/2 TRIPLET", "32T": "1/32 TRIPLET", "2D": "1/2 DOTTED", "4D": "1/4 DOTTED", "8D": "1/8 DOTTED", "16D": "1/16 DOTTED", "2BAR": "2 BARS", "4BAR": "4 BARS", "1/1": "1 BAR" };
for (const k of [18, 30, 112, 83, 91, "g4"]) VALUE_NAMES[k] = { ...(VALUE_NAMES[k] || {}), ...NOTES };
export const MENU_LONG = { "KNOB ACCEL": "KNOB ACCELERATION", "COUNT-IN": "COUNT-IN", "ARP": "ARPEGGIATOR", "SEQ": "SEQUENCER", "SCALE LEDS": "SCALE LIGHTS", "LEDS": "LIGHTS" };
const SRC_IDS = new Set([49, 52, 55, 58, 61, 64, 67, 70]), DST_IDS = new Set([50, 53, 56, 59, 62, 65, 68, 71]);
export const valueMapOf = (key) => (typeof key === "number" && SRC_IDS.has(key) ? VALUE_NAMES.src : typeof key === "number" && DST_IDS.has(key) ? VALUE_NAMES.dst : VALUE_NAMES[key]);
export const longValue = (key, short) => valueMapOf(key)?.[short] ?? short;

const memo = new WeakMap();
export function longDesc(d, key, label) {
  if (!d) return d;
  let m = memo.get(d); if (!m) memo.set(d, (m = new Map()));
  const k = `${key}|${label ?? ""}`;
  let r = m.get(k);
  if (!r) {
    const base = typeof key === "number" ? PART[key]?.[0] : typeof key === "string" && key[0] === "g" ? GLOBAL[+key.slice(1)]?.[0] : null;
    let long = label ?? base ?? d.label;
    if (typeof key === "number" && ESYNC_LONG[d.label] && PART[key]) long = PART[key][0];
    if (typeof key === "string" && key.startsWith("m:")) long = label ?? MASTER[key.slice(2)]?.[0] ?? d.label;
    if (typeof key === "string" && /^x\d+$/.test(key)) long = label ?? ([34, 35, 36, 43, 44, 45].includes(+key.slice(1)) ? d.label : XPART[+key.slice(1)]?.[0]) ?? d.label;
    if ((key === 25 || key === 106) && TWIN_LONG[d.label]) long = label ?? TWIN_LONG[d.label];
    const vm = typeof key === "string" && /^x\d+$/.test(key) ? XVALUE[+key.slice(1)] : valueMapOf(key);
    const names = d.names && vm ? d.names.map((n) => vm[n] ?? n) : d.names;
    r = { ...d, label: long, short: d.label, names };
    if (key === 101) r.blend = true;
    if (key === 26) r.zeroText = "OFF";
    if (key === "x27") r.zeroText = "OFF";
    m.set(k, r);
  }
  return r;
}
export function tipOf(key, d) {
  if (typeof key === "number") return PART[key]?.[1] ?? "";
  if (typeof key === "string" && key[0] === "g") return GLOBAL[+key.slice(1)]?.[1] ?? "";
  if (typeof key === "string" && key.startsWith("m:")) return MASTER[key.slice(2)]?.[1] ?? "";
  if (typeof key === "string" && /^x\d+$/.test(key)) return XPART[+key.slice(1)]?.[1] ?? "";
  return "";
}

export const WHY = {
  "SYNC ON": "TEMPO SYNC is on: the speed is a note value",
  UNUSED: "this control is not used",
  "SEQ ARP": "the arpeggiator's SEQUENCE mode times the steps",
  "NOT IN THIS FIRMWARE": "this unit's firmware does not have it", DIGI: "not in DIGITAL mode",
  "VOICE POLY": "only with MONO or LEGATO", "VOICE ONE NOTE": "only with POLY",
  "GLIDE REUSES": "GLIDE above 0 always takes the nearest voice", "VOICE NOT UNISON": "only with UNISON",
  "GLIDE 0": "only when GLIDE is above 0", "ARP NOT SEQUENCE": "only with ARP MODE SEQUENCE", "VOICE ONE VOICE": "only with POLY",
  "MODULES ARP": "ARP is OFF in SETTINGS > MODULES", "MODULES SEQ": "SEQ is OFF in SETTINGS > MODULES", "MODULES SENDS": "EFFECTS is OFF in SETTINGS > MODULES",
  "TWIN OFF": "the TWIN FILTER's TYPE is OFF", "TWIN COMB": "the comb follows the played note by itself",
  "CHORD OFF": "CHORD TYPE is OFF", "ARP ON": "the arpeggiator plays the chord's notes itself",
};
export const whyText = (code) => (!code || code === "UNUSED" ? "" : WHY[code] ?? code);

export const TAB = { sources: "SOURCES", filters: "FILTERS", dirt: "DIRT", fx: "FX", mod: "MOD", common: "COMMON",
  midimap: "MIDI MAP", patches: "PATCHES", patterns: "PATTERNS", midi: "MIDI", settings: "SETTINGS" };
export const MATRIX_GROUPS = {
  src: [["", [0]], ["LFO", [1, 12, 9, 10]], ["ENV", [2, 11, 14]], ["PLAYING", [3, 4, 5, 6, 7, 8]], ["OTHER", [13, 15, 16, 17, 18]]],
  dst: [["", [0]], ["PITCH", [1, 11, 26, 27, 28, 29, 64]], ["FILTER", [2, 38, 46, 51, 52, 53, 30, 56, 63, 31, 62, 54, 37, 39, 40, 41, 66]], ["AMP", [4, 23, 5, 57, 58, 61, 6, 7, 59, 60, 8, 9, 65]],
    ["ENGINE", [3, 18, 19, 55, 24, 25, 12, 13, 14, 15, 16, 17]], ["AMP ENV", [47, 48, 49, 50]], ["FILTER ENV", [32, 33, 34, 35, 36]], ["LFO", [10, 20, 21, 22]], ["EFFECTS", [43, 44, 45, 42]]],
};
export const GROUP_WORD = { 32: "FILTER ENV ", 33: "FILTER ENV ", 34: "FILTER ENV ", 35: "FILTER ENV ", 36: "FILTER ENV ", 47: "AMP ENV ", 48: "AMP ENV ", 49: "AMP ENV ", 50: "AMP ENV " };
export const CATEGORY_NAMES = ["NONE", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "PERC", "FX", "OTHER", "ARP"];

export function matrixDstFull(part, v, g) {
  const short = L.TP[ID.P_M1SRC + 1].names[v] ?? String(v), M = L.MD;
  if (part && M.TW_CUTOFF != null && twinComb(part) && v === M.TW_CUTOFF) return "TWIN TUNE";
  if (part && M.TW_CUTOFF != null && twinComb(part) && v === M.TW_RES) return "TWIN FEEDBACK";
  const m = /^O([12])P([123])$/.exec(short);
  if (m && part) return `OSC ${m[1]} ${oscControlName(part, m[1] === "2", +m[2] - 1) ?? "NO CONTROL"}`;
  return VALUE_NAMES.dst[short] ?? short;
}
