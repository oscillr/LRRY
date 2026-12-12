// SPDX-License-Identifier: GPL-3.0-only
// L/RRY editor: the patch's pages in the Force arrangement (owner 2026-11-23: "look at force arrangement for the editor, and do it like that ... include graphical
// visualizations also"; design studies/editor-force-layout_2026-11-23.html). The keys, the tabs under each key, the names and the places of the cards are the Force
// skin's own (mpc/tools/gen_skin.py MODULES, PAIRS, SNR, COMMON, NAMES, LAYOUTS); FX is the FM-1's own key (the Force plugin has no effects), in the same look.
// A page: the module's picture top left (two columns, two rows), what shapes it under the picture (a), where it goes in the third column (b, LEVEL and PAN last),
// the stereo field in the fourth. An id is the unit's wide id: below 128 a parameter, 128 and up an extension slot (layout.js XW_BASE). [id, name]: the Force's word.
// No DOM, no I/O.

// the keys of the patch column and their tabs: [tab key, its name]
export const FORCE_KEYS = [
  { key: "sources", label: "SOURCES", subs: [["osc1", "OSC 1"], ["osc2", "OSC 2"], ["snr", "SUB NOISE RING"]] },
  { key: "filters", label: "FILTERS", subs: [["filters", "FILTERS"], ["routing", "ROUTING"]] },
  { key: "dirt", label: "DIRT", subs: [["dirt", "DIRT"]] },
  { key: "fx", label: "FX", subs: [["sends", "EFFECTS"], ["chorus", "CHORUS"], ["delay", "DELAY"], ["reverb", "REVERB"]] },
  { key: "mod", label: "MOD", subs: [["ampenv", "AMP ENV"], ["filterenv", "FILTER ENV"], ["cycle", "CYCLE ENV"], ["lfo1", "LFO 1"], ["lfo2", "LFO 2"], ["lfodest", "LFO DEST"], ["matrix", "MATRIX"]] },
  { key: "common", label: "COMMON", subs: [["common", "COMMON"], ["arp", "ARP"], ["seq", "SEQUENCE"]] },
];
// the key that holds a tab
export const keyOfSub = (sub) => FORCE_KEYS.find((k) => k.subs.some(([s]) => s === sub))?.key ?? null;
// the old tab keys (bookmarks, tests, the roll's buttons): the tab they open now
export const OLD_KEYS = { edit: "osc1", routing: "routing", filter: "filters", effects: "sends", envelope: "ampenv", lfo: "lfo1", matrix: "matrix", arpseq: "arp", roll: "seq", locks: "seq" };

// the Force's words where the unit's short label would not say it (gen_skin.py NAMES, and the pair pages' own)
export const NAMES = { 114: "FILTER ENV DEPTH", 131: "FILTER ENV DEPTH", 14: "LFO 1 DEPTH", 132: "LFO 1 DEPTH", 133: "LFO 2 DEPTH", 117: "LFO 2 DEPTH",
  143: "DIRT B DRIVE", 147: "TWIN CUTOFF", 150: "TWIN RES", 151: "MULTI FILTER PAN", 152: "FILTER BLEND",
  109: "PATCH LEVEL", 41: "GLIDE MODE", 27: "KEY TRACK", 130: "KEY TRACK", 16: "AMP", 6: "PITCH", 7: "TIMBRE", 13: "PITCH", 15: "TIMBRE", 149: "PITCH", 148: "OSC 1 PAN",
  161: "OSC 1", 170: "OSC 2", 137: "SUB OSC", 176: "NOISE", 179: "RING", 180: "MULTI FILTER PAN", 181: "TWIN FILTER PAN", 102: "SYNC" };

// a module page: pic [kind, ids], a: the four places under the picture, b: the third column top to bottom; bypass: the BYPASS key (modbypass.js)
export const MODULE_PAGES = {
  osc1: { pic: ["wave", [156, 162, 163, 164]], a: [156, 162, 163, 164], b: [157, 158, 159, 160] },
  osc2: { pic: ["wave", [165, 171, 172, 173]], a: [165, 171, 172, 173], b: [166, 167, 168, 169] },
  routing: { pic: ["route", [128]], a: [161, 170, 176, 179], b: [128, 101, 180, 181] },
  ampenv: { pic: ["adsr", [1, 2, 3, 4]], a: [1, 2, 3, 4], b: [6, 7, 143, 102] },
  filterenv: { pic: ["adsr", [73, 74, 75, 76]], a: [73, 74, 75, 76], b: [114, 131, 189, 115], names: { 114: "MULTI CUTOFF", 131: "TWIN CUTOFF", 189: "PITCH", 115: "TIMBRE" }, bypass: "fenv" },   // (owner 2026-11-23: the unit's FILTER ENV DEST)
  cycle: { pic: ["cycle", [139, 140, 141, 138, 142]], a: [139, 140, 141, 138], b: [147, 148, 149, 142], bypass: "cycle" },
  lfo1: { pic: ["lfo", [10, 9, 12, 11, 93, 153]], a: [10, 9, 91, 12], b: [92, 11, 93, 153], bypass: "lfo1" },
  lfo2: { pic: ["lfo", [78, 77, 80, 79, 85, 154]], a: [78, 77, 83, 80], b: [84, 79, 85, 154], bypass: "lfo2" },
  lfodest: { pic: ["lfo2", [10, 11, 153, 78, 79, 154]], a: [13, 15, 16, null], b: [150, 151, 152, null] },
};
// a pair page (FILTERS, DIRT): the left unit in the first two columns, the right one in the last two, their pictures between. cells: [column 0..3, row 0..3, id]
export const PAIR_PAGES = {
  filters: { sides: [["MULTI FILTER", "mfilter", ["multi", [47, 45, 46, 48]]], ["TWIN FILTER", "tfilter", ["twin", [43, 106, 25, 129]]]],
    cells: [[0, 0, 45], [1, 0, 46], [2, 0, 106], [3, 0, 25], [0, 1, 47], [1, 1, 27], [2, 1, 43], [3, 1, 130], [0, 2, 114], [1, 2, 14], [2, 2, 131], [3, 2, 132], [0, 3, 117], [1, 3, 48], [2, 3, 133], [3, 3, 129]] },
  dirt: { sides: [["DIRT A", "dirta", ["dirt", [182, 26]]], ["DIRT B", "dirtb", ["dirt", [185, 186]]]],
    cells: [[0, 0, 182], [1, 0, 26], [2, 0, 185], [3, 0, 186], [0, 1, 184], [1, 1, 183], [2, 1, 188], [3, 1, 187]] },
};
// SUB NOISE RING: three groups side by side, each top to bottom (null: an empty place; "pic": the group's picture)
export const SNR = [["SUB OSC", [136, 135, 134, 190]], ["NOISE", ["pic:noise", 191, 174, 175]], ["RING", ["pic:ring", "pic", 177, 178]]];
// COMMON: the Force's VOICE, GLIDE, STEREO (STEREO WIDTH and BASS MONO are the patch's master stage: menu settings 42 and 33), and the FM-1's CHORD
export const COMMON = [["VOICE", [37, 42, 28, 109]], ["GLIDE", [41, 38]], ["CHORD", [81, 82, 155]], ["STEREO", ["m42", "m33"]]];
// the stereo field: the nine stages, top to bottom: [name, pan id, what makes it sound (an id that must be above 0, or a TYPE that must not be OFF)]
export const STAGES = [["OSC 1", 160, 159], ["OSC 2", 169, 168], ["SUB OSC", 190, 134], ["NOISE", 175, 174], ["RING", 178, 177],
  ["MULTI FILTER", 180, null], ["TWIN FILTER", 181, 43], ["DIRT A", 183, 182], ["DIRT B", 187, 185]];
// LAYOUT (slot 0, wide id 128): the Force's diagrams, one a value (gen_skin.py LAYOUTS, from design studies/filter-dirt-layouts_2026-11-22.html):
// [height, boxes [kind i bus / f filter / d DIRT, x, y, w, h, words], wires [x1, y1, x2, y2], sums [x, y], out [x, y]], 520 wide
export const LAYOUTS = [[88,[["i",8,13,54,26,"BUS A"],["d",76,13,78,26,"DIRT A"],["f",168,13,78,26,"MULTI FILTER"],["i",8,49,54,26,"BUS B"],["d",76,49,78,26,"DIRT B"],["f",168,49,78,26,"TWIN FILTER"]],[[62,26,264,26],[264,26,274,44],[62,62,264,62],[264,62,274,44],[290,44,310,44]],[[282,44]],[[312,48]]],[88,[["i",8,13,54,26,"BUS A"],["d",76,13,78,26,"DIRT A"],["f",168,13,78,26,"MULTI FILTER"],["i",8,49,54,26,"BUS B"],["f",304,31,78,26,"TWIN FILTER"],["d",396,31,78,26,"DIRT B"]],[[62,26,264,26],[264,26,274,44],[62,62,264,62],[264,62,274,44],[290,44,304,44],[382,44,396,44],[474,44,494,44]],[[282,44]],[[496,48]]],[88,[["i",8,13,54,26,"BUS A"],["d",76,13,78,26,"DIRT A"],["f",168,13,78,26,"MULTI FILTER"],["i",8,49,54,26,"BUS B"],["f",76,49,78,26,"TWIN FILTER"],["d",168,49,78,26,"DIRT B"]],[[62,26,264,26],[264,26,274,44],[62,62,264,62],[264,62,274,44],[290,44,310,44]],[[282,44]],[[312,48]]],[88,[["i",8,13,54,26,"BUS A"],["f",76,13,78,26,"MULTI FILTER"],["d",168,13,78,26,"DIRT A"],["i",8,49,54,26,"BUS B"],["f",76,49,78,26,"TWIN FILTER"],["d",168,49,78,26,"DIRT B"]],[[62,26,264,26],[264,26,274,44],[62,62,264,62],[264,62,274,44],[290,44,310,44]],[[282,44]],[[312,48]]],[88,[["i",8,13,54,26,"BUS A"],["f",76,13,78,26,"MULTI FILTER"],["i",8,49,54,26,"BUS B"],["f",76,49,78,26,"TWIN FILTER"],["d",212,31,78,26,"DIRT A"],["d",304,31,78,26,"DIRT B"]],[[62,26,172,26],[172,26,182,44],[62,62,172,62],[172,62,182,44],[198,44,212,44],[290,44,304,44],[382,44,402,44]],[[190,44]],[[404,48]]],[88,[["i",8,13,54,26,"BUS A"],["f",76,13,78,26,"MULTI FILTER"],["i",8,49,54,26,"BUS B"],["f",212,31,78,26,"TWIN FILTER"],["d",304,31,78,26,"DIRT A"],["d",396,31,78,26,"DIRT B"]],[[62,26,172,26],[172,26,182,44],[62,62,172,62],[172,62,182,44],[198,44,212,44],[290,44,304,44],[382,44,396,44],[474,44,494,44]],[[190,44]],[[496,48]]],[124,[["i",8,13,54,26,"BUS A"],["f",76,13,78,26,"MULTI FILTER"],["i",8,49,54,26,"BUS B"],["f",76,49,78,26,"TWIN FILTER"],["i",8,85,54,26,"A + B"],["d",76,85,78,26,"DIRT A"],["d",212,49,78,26,"DIRT B"]],[[62,26,172,26],[172,26,182,62],[62,62,172,62],[172,62,182,62],[62,98,172,98],[172,98,182,62],[198,62,212,62],[290,62,310,62]],[[190,62]],[[312,66]]],[124,[["i",8,13,54,26,"BUS A"],["d",76,13,78,26,"DIRT A"],["i",8,49,54,26,"BUS B"],["d",76,49,78,26,"DIRT B"],["i",8,85,54,26,"A + B"],["f",76,85,78,26,"MULTI FILTER"],["f",212,49,78,26,"TWIN FILTER"]],[[62,26,172,26],[172,26,182,62],[62,62,172,62],[172,62,182,62],[62,98,172,98],[172,98,182,62],[198,62,212,62],[290,62,310,62]],[[190,62]],[[312,66]]],[160,[["i",8,13,54,26,"BUS A"],["f",76,13,78,26,"MULTI FILTER"],["i",8,49,54,26,"BUS B"],["f",76,49,78,26,"TWIN FILTER"],["i",8,85,54,26,"A + B"],["d",76,85,78,26,"DIRT A"],["i",8,121,54,26,"A + B"],["d",76,121,78,26,"DIRT B"]],[[62,26,172,26],[172,26,182,80],[62,62,172,62],[172,62,182,80],[62,98,172,98],[172,98,182,80],[62,134,172,134],[172,134,182,80],[198,80,218,80]],[[190,80]],[[220,84]]]];
