// SPDX-License-Identifier: GPL-3.0-only
export const MODULES = {
  mfilter: { bit: 0, label: "MULTI FILTER", what: "pass" },
  tfilter: { bit: 1, label: "TWIN FILTER", what: "pass" },
  lfo1: { bit: 2, label: "LFO 1", what: "send" },
  lfo2: { bit: 3, label: "LFO 2", what: "send" },
  fenv: { bit: 4, label: "FILTER ENV", what: "send" },
  cycle: { bit: 5, label: "CYCLE ENV", what: "send" },
  dirta: { bit: 6, label: "DIRT A", what: "pass" },
  dirtb: { bit: 7, label: "DIRT B", what: "pass" },
  sends: { bit: 10, label: "EFFECTS", what: "skip" },
};
export const GLOBALS = {
  chorus: { bit: 0, label: "CHORUS", what: "skip" },
  delay: { bit: 1, label: "DELAY", what: "skip" },
  reverb: { bit: 2, label: "REVERB", what: "skip" },
  stereo: { bit: 3, label: "STEREO MASTER", what: "skip" },
};
export const EFFECT_KEYS = ["sends"];
export const PART_EFFECT_BITS = EFFECT_KEYS.reduce((m, k) => m | 1 << MODULES[k].bit, 0);
export const GLOBAL_ALL = Object.values(GLOBALS).reduce((m, g) => m | 1 << g.bit, 0);
export const MASK_PART = 0x4FF, MASK_GLOBAL = 15;
export const hasBit = (mask, spec) => ((mask | 0) >> spec.bit & 1) === 1;
export const flip = (mask, spec, max) => ((mask | 0) ^ (1 << spec.bit)) & max;
export const lo7 = (m) => m & 127, hi7 = (m) => (m >> 7) & 127, join7 = (lo, hi) => (lo & 127) | (hi & 127) << 7;
