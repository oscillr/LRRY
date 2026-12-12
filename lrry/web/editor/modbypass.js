// SPDX-License-Identifier: GPL-3.0-only
// 1.1 editor: BYPASS (owner, HANDOFF_V2 item 61a, round 2). A TEMPORARY switch per module and per effect for sound design: a bypassed filter passes the sound unchanged, a bypassed LFO or envelope sends nothing to
// its destinations, a bypassed effect is skipped. The unit holds bits (volatile: never saved with a patch or a project; gone after power off). A part's bits (its modules and its effects) also clear when a sound loads into that part; the SHARED mask (the buses and master stages) does NOT clear on a sound load, it stays until pressed again (owner, 2026-10-25). No saved value is ever changed.
// EDITOR_PROTOCOL.md, "BYPASS (proposal)". No DOM, no I/O.
// The part (two bytes of 7 bits; bits 0..7 and 10 used): its modules and its sends. Global (one byte, 4 bits used): the shared buses and the master stage.
export const MODULES = {
  mfilter: { bit: 0, label: "MULTI FILTER", what: "pass" },
  tfilter: { bit: 1, label: "TWIN FILTER", what: "pass" },
  lfo1: { bit: 2, label: "LFO 1", what: "send" },
  lfo2: { bit: 3, label: "LFO 2", what: "send" },
  fenv: { bit: 4, label: "FILTER ENV", what: "send" },
  cycle: { bit: 5, label: "CYCLE ENV", what: "send" },
  dirta: { bit: 6, label: "DIRT A", what: "pass" },   // (owner 2026-12-03: the unit's DRY at 100 %: only its clean input passes)
  dirtb: { bit: 7, label: "DIRT B", what: "pass" },
  sends: { bit: 10, label: "EFFECTS", what: "skip" },   // (owner 2026-12-07: EFFECTS, was SENDS)
};
export const GLOBALS = {
  chorus: { bit: 0, label: "CHORUS", what: "skip" },
  delay: { bit: 1, label: "DELAY", what: "skip" },
  reverb: { bit: 2, label: "REVERB", what: "skip" },
  stereo: { bit: 3, label: "STEREO MASTER", what: "skip" },
};
export const EFFECT_KEYS = ["sends"];
export const PART_EFFECT_BITS = EFFECT_KEYS.reduce((m, k) => m | 1 << MODULES[k].bit, 0);   // 1024
export const GLOBAL_ALL = Object.values(GLOBALS).reduce((m, g) => m | 1 << g.bit, 0);        // 15
export const MASK_PART = 0x4FF, MASK_GLOBAL = 15;   // (core.h BY_ALL, BYS_ALL: bits 8, 9 and 4 are reserved)
export const hasBit = (mask, spec) => ((mask | 0) >> spec.bit & 1) === 1;
export const flip = (mask, spec, max) => ((mask | 0) ^ (1 << spec.bit)) & max;
export const lo7 = (m) => m & 127, hi7 = (m) => (m >> 7) & 127, join7 = (lo, hi) => (lo & 127) | (hi & 127) << 7;
