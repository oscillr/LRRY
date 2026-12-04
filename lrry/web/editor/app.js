// SPDX-License-Identifier: GPL-3.0-only
// L/RRY editor: the page. A fixed full-window layout of two columns: PART 1 | GLOBAL (GLOBAL always on the right), each with its own tab strip.
// The unit's pages (PATCHES, SETTINGS) open under the header from its tabs (owner 2026-11-24: no PARTS / GLOBAL switch). T0229 (owner): the page never scrolls: it fits 1920 x 1080, 1440 x 900 and 1280 x 720,
// below 1260 x 600 inside the browser the whole page is scaled down (fitPage); no notes on the page (tooltips only), a control that does not apply is not drawn.
// 2026-11-23 (owner): the patch column in the Force arrangement, with pictures of what the values do (forcepages.js, viz.js).
// The pages are made from layout.json (the firmware's own tables), the values come from the unit (GET / SET / WATCH) or from the simulated unit.
import { h, clear, ask } from "./ui_util.js";
import { Cell } from "./controls.js";
import { xdescOf, X, XW_BASE, slotWhy, partWord, twinWhy, twinX, twinComb } from "./layout.js";
import { L, ID, valueText, PART_TABS, GLOBAL_TABS, partTabs, SEQ_PARAMS, descOf, gdescOf, ginert, dmdAfterMode, inertReason, dstWhy, dstOffered, dlyMode, pageByTitle, matrixSlots, unusedLabel } from "./layout.js";
import { Unit } from "./unit.js";
import { Link } from "./link.js";
import { themeVars, look11Vars, isDark, paletteName } from "./theme.js";
import { CMD, parseMenu } from "./proto.js";
import { buildPatches, buildPatterns, buildSettings, buildMidi, buildMidiMap } from "./panels.js";
import { handleFile } from "./patches_ui.js";
import { dropZone, guardPage, hasFiles, hasSlot, slotOf, filesOf } from "./dropzone.js";
import { PatternStore } from "./roll.js";
import { createRollView } from "./rollview.js";
import { createLocksView } from "./lockview.js";
import { sysexGranted, watchUnit, HINT } from "./autoconnect.js";
import { longDesc, tipOf, whyText, TAB, CATEGORY_NAMES, MATRIX_GROUPS, GROUP_WORD, VALUE_NAMES, matrixDstFull } from "./labels.js";
import { voiceWhy, modulesWhy, strumWhy } from "./layout.js";
import { UndoStack } from "./undo.js";
import { MODULES, GLOBALS, PART_EFFECT_BITS, GLOBAL_ALL, MASK_PART, MASK_GLOBAL, hasBit, flip } from "./modbypass.js";
import { seedDemo, enableDemoSources } from "./demo11.js";
import { FORCE_KEYS, OLD_KEYS, keyOfSub, NAMES, MODULE_PAGES, PAIR_PAGES, SNR, COMMON, STAGES } from "./forcepages.js";
import { PICTURES, field as fieldPic } from "./viz.js";

const params = new URLSearchParams(location.search);
// 1.1: the DEMO MODE (?demo=1, or the single file LRRY_EDITOR_DEMO.html, which sets window.__LRRY_DEMO_FILE): the simulated unit (with some content, demo11.js), no MIDI, no network.
// "#nodemo" on the single file turns it off (the real unit path is the same code as always). ?mock=1 stays the plain simulated unit of the tests.
const DEMO = params.get("demo") != null ? params.get("demo") !== "0" : !!window.__LRRY_DEMO_FILE && !/nodemo/.test(location.hash);
const MOCK = params.get("mock") ?? (DEMO ? "1" : null);
if (DEMO) enableDemoSources();
const $ = (id) => document.getElementById(id);
const app = { unit: null, tabs: ["sources"], sub: [{}], gtab: "patches", view: "parts", cells: [], sig: [], cols: [], mock: null, midi: null, refreshers: new Set(), target: 0, pal: null, stores: [], rollViews: [], overlay: null,
  undo: new UndoStack() };
window.__app = app;

// ---- messages
let msgTimer;
export function say(text, kind = "") {
  const e = $("msg"); e.textContent = text; e.className = "msg " + kind; clearTimeout(msgTimer);
  if (kind === "good") msgTimer = setTimeout(() => { if (e.textContent === text) e.textContent = ""; }, 6000);
}
app.say = say;
app.soundName = (p) => soundName(p);
app.fail = (e) => say(e.message || String(e), "warn");
// a write that reports its own errors
app.run = async (label, fn) => { try { say(label + " ..."); const r = await fn(); say(label + ": done.", "good"); return r; } catch (e) { app.fail(e); return undefined; } };

// ---- cells
let building = "head";                                    // the column whose tab is being built (fill): the refreshers a card registers belong to it
function reg(cell) { app.cells.push(cell); return cell; }
// 0.2.25: the editor's long labels, value names and tooltips (labels.js; the unit keeps its short ones), and the VOICE hide rule (layout.js voiceWhy)
const keyOf = (p, id) => id;
function partCell(p, id, opt = {}) {
  const u = () => app.unit;
  return reg(new Cell({
    desc: () => longDesc(descOf(u().parts[p], id), keyOf(p, id), opt.label),
    value: () => u().parts[p].p[id],
    set: (v) => edit(p, id, v),
    inert: () => inertReason(u().parts[p], id) ?? voiceWhy(u().parts[p], id) ?? modulesWhy(u().menu, id, u().parts[p]),
    tip: (d) => tipOf(keyOf(p, id), d), whyText,
    ...(opt.src || {}),
  }, opt));
}
const PN = () => partWord();   // (the unit's word for the sound: THE SOUND with one part)
// an extension slot (protocol scope 2) as a control: the unit has 15 stored values without a parameter id (firmware ext.h); the part holds them in part.x. twin: the TWIN FILTER's hide rule (layout.js twinWhy)
function xCell(p, k, opt = {}) {
  const u = () => app.unit, key = `x${k}`;
  return reg(new Cell({
    desc: () => longDesc(xdescOf(u().parts[p], k), key, opt.label),
    value: () => u().parts[p].x?.[k] ?? L.XTP[k].def,
    set: (v) => editX(p, k, v),
    inert: () => (!u().hasX ? "NOT IN THIS FIRMWARE" : opt.twin ? twinWhy(u().parts[p], twinX(k)) : opt.why ? opt.why(u().parts[p]) : null),   // (opt.why: a slot's own hide rule, STRUM's)
    tip: (d) => tipOf(key, d), whyText,
  }, opt));
}
function editX(p, k, v) {
  const u = app.unit; if (!u) return;
  const was = u.parts[p].x?.[k];
  guardWrite(() => u.writeX(p, k, v));
  app.undo.record(p, `x${k}`, was, u.parts[p].x?.[k]);
}
// The delay MODE as the unit does it: DIGITAL or PING-PONG (2026-12-02: RANDOM / OCT UP and their CHANCE are gone; layout.js dmdAfterMode changes nothing now).
let dmdAuto = false;
function writeGlobalMode(id, v) {
  const u = app.unit, was = u.g[ID.G_DMODE];
  const done = u.writeGlobal(id, v);
  if (id === ID.G_DMDEP) dmdAuto = false;
  if (id !== ID.G_DMODE) return done;
  const r = dmdAfterMode(u.g, was, u.g[ID.G_DMODE], dmdAuto);
  dmdAuto = r.auto;
  if (r.depth != null) u.writeGlobal(ID.G_DMDEP, r.depth);
  return done;
}
function globalCell(id) {
  return reg(new Cell({ desc: () => longDesc(gdescOf(app.unit.g, id), `g${id}`), value: () => app.unit.g[id], set: (v) => { app.undo.record("g", id, app.unit.g[id], v); guardWrite(() => writeGlobalMode(id, v)); },
    inert: () => ginert(app.unit.g, id) ?? modulesWhy(app.unit.menu, id), tip: (d) => tipOf(`g${id}`, d), whyText }));
}
// a MENU setting as a card (the MASTER stages): d the layout's descriptor, key its labels.js key; toShown / toStored convert
function menuCell(id, d, key, opt = {}) {
  const item = () => app.unit?.menu?.find((m) => m.id === id), to = opt.toShown || ((v) => v), from = opt.toStored || ((v) => v);
  return reg(new Cell({ desc: () => longDesc(d, key, opt.label), value: () => to(item()?.value ?? opt.def ?? d.def),
    set: (v) => guardWrite(() => {                      // (coalesced like a parameter: a drag sends what it needs, the last value always; unit.idle() waits for it)
      const it = item(), was = it?.value, nv = from(v);
      if (it) it.value = nv;
      app.undo.record("m", id, was, nv);
      app.unit.queueWrite(`m:${id}`, nv, async (val) => { await app.unit.setMenu(id, val); app.refresh(); });
      app.refresh();
      return app.unit.idle();
    }),
    inert: () => (!item() ? "NOT IN THIS FIRMWARE" : opt.inert ? opt.inert() : null), tip: (dd) => tipOf(key, dd), whyText }, opt.cell || {}));
}
function guardWrite(fn) { try { return fn(); } catch (e) { app.fail(e); } }
// an edit of part p
function edit(p, id, v) {
  const u = app.unit; if (!u) return;
  const was = u.parts[p].p[id];
  guardWrite(() => u.writeParam(p, id, v));
  app.undo.record(p, id, was, u.parts[p].p[id]);
}
// UNDO (0.2.25): the old values go back to the unit (writes, not loads)
async function undoWrite(where, id, v) {
  const u = app.unit; if (!u) return;
  if (where === 0 && typeof id === "string") u.writeX(where, +id.slice(1), v);   // ("x6": an extension slot)
  else if (where === 0) u.writeParam(where, id, v);
  else if (where === "g") u.writeGlobal(id, v);
  else if (where === "m") await u.setMenu(id, v);
}
async function doUndo(where = null) {
  try {
    const e = await app.undo.undo(undoWrite, where);
    say(e ? `Undone: ${e.label ?? describeUndo(e.items[0])}.` : "Nothing to undo.", e ? "good" : "warn"); app.refresh();
  } catch (err) { app.fail(err); }
}
function describeUndo(x) {
  if (x.where === 0 && typeof x.id === "string") return `${PN(x.where)} ${longDesc(xdescOf(app.unit.parts[x.where], +x.id.slice(1)), x.id)?.label ?? x.id}`;
  if (x.where === 0) return `${PN(x.where)} ${longDesc(descOf(app.unit.parts[x.where], x.id), keyOf(x.where, x.id))?.label ?? x.id}`;
  if (x.where === "g") return longDesc(gdescOf(app.unit.g, x.id), `g${x.id}`)?.label ?? `global ${x.id}`;
  return app.unit.menu?.find((m) => m.id === x.id)?.name ?? "a setting";
}
app.doUndo = doUndo;
document.addEventListener("keydown", (ev) => {   // Ctrl / Cmd + Z: the newest edit (the piano roll and text fields keep their own)
  if (!(ev.ctrlKey || ev.metaKey) || ev.altKey || ev.shiftKey || ev.key.toLowerCase() !== "z" || ev.defaultPrevented) return;
  if (ev.target.closest?.(".roll") || /^(INPUT|TEXTAREA)$/.test(ev.target.tagName) && !/^(range|checkbox|radio|button)$/.test(ev.target.type)) return;
  if (!app.unit || app.overlay) return;
  ev.preventDefault(); doUndo();
});
// a card (T0229, owner): its title a tinted tab on the card's top line (editor.css .card > h3 .ttl), the card's tools at the right of that line (BYPASS, the reset ↺),
// then its controls. No subtitle and no note: what the card does and why a control is not drawn now is the title's tooltip (opt.tip, then the reasons of the
// hidden controls). Every card is the full width of its area (editor.css). opt.reset: false for none; opt.bypass: a BYPASS key
function card(title, cells, opt = {}) {
  const tools = h("span", { class: "cardtools" });
  const bbtn = opt.bypass ? bypassButton(opt.bypass) : null;      // BYPASS: temporary, the unit holds it; the box is greyed while it is on
  if (bbtn) tools.append(bbtn);
  if (opt.reset !== false && cells.length) tools.append(h("button", { type: "button", class: "ghost small rst", text: "↺", "aria-label": `${title}: defaults`, title: `Defaults: every control of ${title} back to its default value (UNDO brings them back)`, onclick: () => resetCells(title, cells) }));
  const ttl = h("span", { class: "ttl", text: title });
  // 1.1 (owner items 12, 23): a box can hold several rows (opt.rows: the unit's pages one under the other: its own settings, then its destination amounts); a row is a grid of four
  const grids = opt.rows ? opt.rows.map((r) => h("div", { class: "grid k4" }, r.map((c) => c.el))) : null;
  const grid = grids ? grids[0] : h("div", { class: "grid" }, cells.map((c) => c.el));
  const el = h("section", { class: "card" + (opt.cls ? " " + opt.cls : "") + (grids ? " rows" : "") }, h("h3", {}, ttl, tools), ...(grids ?? [grid]));
  if (grids) { const rg = () => grids.forEach((g, i) => { g.hidden = opt.rows[i].every((c) => c.disabled); }); rg.col = building; app.refreshers.add(rg); }
  const tip = () => {                                     // the title's tooltip: what the card is, and what is not drawn now and why
    const gone = cells.filter((c) => c.disabled && c.why).map((c) => `${c.desc?.label}: ${c.why}`);
    const t = [opt.tip, gone.length ? `Not shown now: ${gone.join("; ")}.` : ""].filter(Boolean).join("\n");
    if (ttl.title !== t) ttl.title = t;
  };
  tip.col = building; app.refreshers.add(tip);
  if (opt.hideEmpty && cells.length) {                    // a card whose controls are all hidden is not drawn either (TWIN MOD and TWIN CHAIN while TYPE is OFF)
    const gone = () => { el.hidden = cells.every((c) => c.disabled); };
    gone.col = building; app.refreshers.add(gone);
  }
  el.grid = grid;
  if (bbtn) bbtn.attachTo?.(el);
  return el;
}
// BYPASS (1.1, owner; modbypass.js): ONE small button in the corner of a filter, LFO, envelope or effect box. For sound design only: the unit holds a bit per module (volatile: never saved with the patch, no saved
// value changes, gone after power off or when a sound loads). The state is shown by the lit button and the greyed box, nothing else. A unit without the bypass has no button.
// key: "p0:mfilter" (a part's module or effect), "bus:chorus" / "m:stereo" (shared), "dry" (every effect at once)
function bypassSpec(key) {
  if (key === "dry") return { dry: true, label: "every effect" };
  const [a, b] = key.split(":");
  if (a === "p0" || a === "p1") return MODULES[b] ? { part: +a[1], spec: MODULES[b] } : null;
  return GLOBALS[b] ? { glob: true, spec: GLOBALS[b] } : null;
}
const bypassWhat = (spec) => (spec.what === "pass" ? "the sound passes it unchanged" : spec.what === "send" ? "it sends nothing" : "it is skipped");
function bypassButton(key) {
  const sp = bypassSpec(key); if (!sp) return h("span");
  const b = h("button", { type: "button", class: "ghost small byp modbyp", "aria-pressed": "false", text: sp.dry ? "DRY" : "BYPASS" });
  let box = null;
  const state = () => {
    const u = app.unit; if (!u) return false;
    if (sp.dry) return u.parts.map((_, p) => p).every((p) => (u.bypassMask(p) & PART_EFFECT_BITS) === PART_EFFECT_BITS) && (u.bypG & GLOBAL_ALL) === GLOBAL_ALL;
    return hasBit(sp.glob ? u.bypG : u.bypassMask(sp.part), sp.spec);
  };
  b.addEventListener("click", async () => {
    const u = app.unit; if (!u) return;
    const was = state();
    try {
      if (sp.dry) { for (const p of u.parts.map((_, k) => k)) await u.writeBypass(p, was ? u.bypassMask(p) & ~PART_EFFECT_BITS : u.bypassMask(p) | PART_EFFECT_BITS); await u.writeBypassGlobal(was ? u.bypG & ~GLOBAL_ALL : u.bypG | GLOBAL_ALL); }
      else if (sp.glob) await u.writeBypassGlobal(flip(u.bypG, sp.spec, MASK_GLOBAL));
      else await u.writeBypass(sp.part, flip(u.bypassMask(sp.part), sp.spec, MASK_PART));
      say(was ? `${sp.spec?.label ?? "DRY"}: back in the sound.` : `${sp.spec?.label ?? "DRY"}: bypassed for now (not saved with the patch).`, "good");
    } catch (e) { app.fail(e); }
    app.refresh();
  });
  const upd = () => {
    const u = app.unit, on = state(), has = !!u?.hasBypass, name = sp.spec?.label ?? "every effect and the shared stages";
    b.hidden = !has; b.setAttribute("aria-pressed", String(on)); b.classList.toggle("on", on);
    box?.classList.toggle("bypassed", on && has && !sp.dry);
    b.title = (on ? `${name}: bypassed. ` : `Takes ${name} out of the sound for now (${sp.dry ? "every effect is skipped" : bypassWhat(sp.spec)}). `) + "Only for trying a sound: nothing saved changes, it is not saved with the patch and it ends when a sound loads or the unit is switched off." + (on ? " Press to bring it back." : "");
  };
  upd.col = sp.dry ? "head" : sp.glob ? 2 : sp.part; app.refreshers.add(upd); upd();
  b.attachTo = (el) => { box = el; upd(); };
  return b;
}
// RESET of a card (0.2.25): every shown control of the card to its default, one undo step
async function resetCells(title, cells) {
  const todo = cells.filter((c) => !c.disabled && c.desc && c.src.value() !== c.src.desc().def);
  if (!todo.length) { say(`${title}: everything is at its default already.`); return; }
  const top = app.undo.list.length;
  app.undo.noMerge = true;
  try { for (const c of todo) await c.src.set(c.src.desc().def); } finally { app.undo.noMerge = false; }
  app.undo.group(`${title} back to defaults`, app.undo.list.splice(top).flatMap((e) => e.items));
  say(`${title}: back to the default values (UNDO brings them back).`, "good"); app.refresh();
}
// ---- one control of a page: a parameter or an extension slot, with the knob mark of the unit's page (i: the knob, 0 .. 3; -1: none)
// DRIVE reads BITS on CRUSH (the unit: 24 down to 1 bits)
const crushTexts = Array.from({ length: 128 }, (_, v) => String(24 - Math.trunc((v * 23 + 63) / 127)));
const CRUSH = 5;
function unitCell(p, title, id, i, label) {
  const knob = i + 1, bitsOf = (typeKey) => () => (app.unit.parts[p].x?.[typeKey] === CRUSH);
  if (id >= XW_BASE) {
    const k = id - XW_BASE;
    const c = xCell(p, k, { knob, ...(label ? { label } : {}), why: (part) => slotWhy(part, k) });
    if (k === X.X_DBDRV) return bitsCell(c, bitsOf(X.X_DBTYPE));
    return c;
  }
  const c = partCell(p, id, { knob, ...(label ? { label } : {}) });
  if (id === ID.P_DRV2) return bitsCell(c, bitsOf(X.X_DATYPE));
  return c;
}
// the DRIVE cell of a dirt unit set to CRUSH: it is called BITS and shows the bit depth
const bitsMemo = new WeakMap();
function bitsCell(c, onCrush) {
  const was = c.src.desc;
  c.src.desc = () => {
    const d = was();
    if (!onCrush()) return d;
    let b = bitsMemo.get(d); if (!b) bitsMemo.set(d, (b = { ...d, label: "BITS", texts: crushTexts }));
    return b;
  };
  return c;
}
const PAGE_TIPS = {
  "OSC 1": "The first oscillator: its MODEL and the controls that MODEL has.",
  "OSC 2": "The second oscillator: its MODEL and the controls that MODEL has.",
  "TUNING": "The pitch of both oscillators: COARSE in semitones, FINE in cents.",
  "OSC MIXER": "The level and pan of both oscillators (the same values as the unit's GLO > MIXER: OSC 1 and MIXER: OSC 2).",
  "SUB OSC": "A wave one or two octaves below the played note, added to the sound. LEVEL 0 switches it off.",
  "NOISE": "The colour of the noise: WHITE, PINK or BROWN.",
  "SOURCE MIXER": "The level and pan of the noise and of the ring modulator (OSC 1 x OSC 2).",
  "VOICE 1/2": "How the sound plays its notes.", "VOICE 2/2": "How the sound glides, and its own loudness.",
  "MULTI FILTER 1/2": "The multimode filter.", "MULTI FILTER 2/2": "How far the played key, the FILTER ENV and LFO 1 move the cutoff, and where the filter sits in the stereo picture.",
  "TWIN FILTER": "The second filter, after MULTI FILTER. TYPE OFF leaves it out. LINK ON: its cutoff follows MULTI FILTER's and OFFSET is the distance between them. COMB is a row of peaks tuned to the note.",
  "TWIN MOD": "How far the played key, the FILTER ENV and the LFOs move TWIN FILTER's cutoff.",
  "TWIN CHAIN": "LAYOUT: how the two filters and the two DIRT units are wired. How the filters are mixed, and where TWIN FILTER sits in the stereo picture.",
  "DIRT A": "The first overload unit. TYPE OFF leaves it out. On CRUSH DRIVE reads BITS.",
  "DIRT B 1/2": "The second overload unit. TYPE OFF leaves it out. Where it sits against DIRT A and the filters: LAYOUT on ROUTING.",
  "DIRT B 2/2": "Where DIRT B sits in the stereo picture.",
  "MIXER 1/3": "The level and pan of both oscillators.", "MIXER 2/3": "The level of the SUB and the noise, and the pan of the SUB and the noise.", "MIXER 3/3": "The level and pan of the ring modulator.",
  "FILTER BALANCE 1/2": "How each source is shared between MULTI FILTER and TWIN FILTER.",
  "FILTER BALANCE 2/2": "How the SUB OSC is shared between MULTI FILTER and TWIN FILTER.",
  "STAGE PAN": "Where each stage sits in the stereo picture.",
};
// ---- the patch's pages in the Force arrangement (2026-11-23, owner: "look at force arrangement for the editor, and do it like that ... include graphical visualizations also";
// design studies/editor-force-layout_2026-11-23.html). The keys, their tabs and the cards' places are L/RRY's Force pages (forcepages.js); on a module page the picture is top left,
// what shapes the module under it, where it goes in the third column, the stereo field in the fourth. The pictures (viz.js) are drawn again whenever a value changes.
export const CYCLE_TAB = "cycle";
app.cycleTab = CYCLE_TAB;
const addRef = (col, f) => { f.col = col; app.refreshers.add(f); return f; };
// ONE PAGE (owner 2026-11-23: "fit it in one page, everything ... the sequencer can be on another page or the mod matrix on another tab"): one SOUND key holds every page; MATRIX and SEQUENCE beside it
const ONE_PAGE = true;
const MORE_SUBS = ["arp", "matrix", "seq"];   // (owner 2026-11-23: "put the Arp, matrix and Seq on the same extra tab")
const SOUND = { key: "sound", label: "SOUND", subs: FORCE_KEYS.flatMap((k) => k.subs.filter(([s]) => !MORE_SUBS.includes(s))) };
const MORE = { key: "more", label: "ARP · SEQUENCE", subs: [["arp", "ARP"], ["seq", "SEQUENCE"]] };
// the header's tabs (owner 2026-11-24: "SOUND, MATRIX, ARP · SEQUENCE, PATCHES, SETTINGS"; no PARTS / GLOBAL switch: L/RRY has no parts): MATRIX a tab of its own;
// PATCHES and SETTINGS open the unit's pages under the header, their own small strip holds the pages that belong with them
const MATRIXT = { key: "matrix", label: "MATRIX", subs: [["matrix", "MATRIX"]] };
const GROUPS = { patches: ["patches"], settings: ["settings", "midi", "midimap"] };   // (owner 2026-11-24: PATTERNS a column beside the patches, not a tab)
const GTABS = [{ key: "patches", label: "PATCHES", glob: true }, { key: "settings", label: "SETTINGS", glob: true }];
const groupOf = (gtab) => Object.keys(GROUPS).find((g) => GROUPS[g].includes(gtab)) ?? "patches";
// the bands of the one page, top to bottom: a page, or a stack of pages one under the other; u: its width in places (a band is 14)
// (owner 2026-11-23: smaller pictures, the sections set apart): rows of framed sections; a section holds rows of pages; every page is two places tall,
// its picture one column wide; [page, columns]
// COLUMNS (owner 2026-11-23 round 4: "make them in columns, not rows ... where it's logical, they are in the perfect order, not too big, not too small"):
// three columns in the signal's order; a section a stack of module boxes; a box's controls in lines, one line a group that belongs together
// (the module's own settings, then where it goes: the destination amounts marked); its picture small at the left of its lines
const COLUMNS = [
  [["SOURCES", ["osc1", "osc2", "sub", "noise", "ring"]], ["COMMON", ["common"]]],
  [["ROUTING", ["routing"]], ["FILTERS", ["mfilter", "tfilter"]]],
  [["DIRT", [["dirta", "dirtb"]]], ["ENVELOPES", ["ampenv", "filterenv", "cycle"]]],
  [["LFO", ["lfo1", "lfo2"]], ["FX", ["chorus", "delay", "reverb"]]]];
const ARR = "2";   // the grid page (owner 2026-11-24, Fable round 4: the mixer, FILTERS · DIRT together, small knobs on one grid)
const FD = "FILTERS · DIRT";
const BUSES = [["dirta", "mfilter"], ["dirtb", "tfilter"]];
const ARRS = {
  2: [{ fr: "3fr 9fr 6fr 5fr", flex: "1 1 auto", cols: [[["SOURCES", ["osc1", "osc2", ["sub", "noise"]]]], [{ row: [["ROUTING", ["routing"]], ["STEREO", ["stereo"]]] }, ["MIXER", ["mixer"]]], [[FD, [BUSES]]], [["FX", ["chorus", "delay", "reverb"]], ["COMMON", ["common"]]]] },
      { fr: "1fr", flex: "0 0 auto", cols: [[["MOD", [["ampenv", "filterenv", "cycle", "lfo1", "lfo2"]]]]] }],
};
// every PAN stands out from the other controls (owner 2026-11-23, said many times): the stages' PANs, the PANs a modulation moves, the PATCH's PAN
const PANS = new Set([160, 169, 190, 175, 178, 180, 181, 183, 187]);   // (not the amounts a modulation moves a PAN by: those are modulation, owner 2026-11-23)
// ROUTING's balances of a source between bus A and bus B: the bar's ends read A and B, no number (owner 2026-11-23)
const AB = new Set([161, 170, 137, 176, 179]);
// the SUB's BUS (owner 2026-12-02: "one knob ... on the left A, on the middle B, and on the right C"): its knob reads A at the left and C at the right, and its value shows where the sub goes
const SUBBUS = 137;
function abMark(c, id) {
  if (!AB.has(id)) return;
  c.el.classList.add("ab");
  if (id !== SUBBUS) return;
  c.el.classList.add("abc");   // (its value shows, as the unit's: A, A31 B69, B, B60 C40, C)
}
const forceKey = (key) => (key === "sound" ? SOUND : key === "more" ? MORE : key === "matrix" ? MATRIXT : FORCE_KEYS.find((k) => k.key === key));
const subOf = (p) => app.sub[p]?.[app.tabs[p]] ?? forceKey(app.tabs[p])?.subs[0][0];
const isSeq = (p) => (ONE_PAGE ? app.tabs[p] === "more" : app.tabs[p] === "common" && subOf(p) === "seq");
app.subOf = subOf;
// a value for the pictures: { v, min, max, name } (id: a wide id, "g<id>" a shared value, "m<id>" a MENU setting)
function vget(p) {
  const u = app.unit, part = u.parts[p];
  return (id) => {
    if (id == null) return {};
    let d, v;
    if (typeof id === "string" && id[0] === "g") { const k = +id.slice(1); d = L.GP[k]; v = u.g[k]; }
    else if (typeof id === "string" && id[0] === "m") { const it = u.menu?.find((m) => m.id === +id.slice(1)); return it ? { v: it.value, min: it.min, max: it.max, name: null } : {}; }
    else if (id >= XW_BASE) { const k = id - XW_BASE; d = L.XTP[k]; v = part.x?.[k] ?? d?.def; }
    else { d = L.TP[id]; v = part.p[id]; }
    if (!d || v == null) return {};
    return { v, min: d.min, max: d.max, name: d.names ? d.names[v - d.min] ?? null : null };
  };
}
// a picture: drawn again when what it shows changes
function picEl(p, kind, ids, cls = "") {
  const el = h("div", { class: "fpic" + (cls ? " " + cls : "") });
  let last = "";
  const names = kind === "lfo2" ? `<span class="fpicname" style="top:4px">LFO 1</span><span class="fpicname" style="top:50%">LFO 2</span>` : "";   // (LFO DEST: the two LFOs, named as on the Force)
  addRef(p, () => { const s = names + PICTURES[kind](vget(p), ids); if (s !== last) { el.innerHTML = s; last = s; } });
  return el;
}
// the stereo field (the Force's fourth column): each stage's place from its PAN, lit while it sounds; the patch's STEREO WIDTH under it
// the STEREO FIELD box of the columns page: the picture, and at its right the patch's STEREO WIDTH and BASS MONO (owner 2026-11-23)
function fieldBox(p) {
  const el = card("", [], { reset: false, bypass: "m:stereo" });   // (owner 2026-12-04: one BYPASS for the stereo panel: WIDTH and BASS MONO together, the whole box greys)
  const w = fcell(p, "m42"), b = fcell(p, "m33");
  el.grid.className = "ffieldbox";
  el.grid.replaceChildren(fieldEl(p), h("div", { class: "fstereo" }, w.el, b.el));
  return el;
}
function fieldEl(p) {
  const el = h("div", { class: "ffield", title: "STEREO FIELD: where each stage sits from left to right (its PAN). A lit dot sounds now; WIDTH is the patch's STEREO WIDTH (COMMON)." });
  let last = "";
  const draw = () => {
    const g = vget(p), n01 = (x) => (x.max > x.min ? (x.v - x.min) / (x.max - x.min) : 0.5);
    const st = STAGES.map(([name, pan, on]) => [name, n01(g(pan)), on == null || (g(on).v | 0) !== 0]);
    const w = g("m42");
    const s = `<span class="fttl">STEREO FIELD</span>` + fieldPic(st, w.v != null ? w.v / 100 : null, el.clientWidth > 60 ? Math.round(el.clientWidth - 12) : 180, el.closest(".fcols") ? Math.max(130, el.clientHeight - 6) : el.closest(".fone") ? el.clientHeight - (el.closest(".fsec.fixed") ? 8 : 20) : 0, !!el.closest(".fone"));   // (owner 2026-11-23: its own size, never spread over the column)
    if (s !== last) { el.innerHTML = s; last = s; }
  };
  addRef(p, draw);
  new ResizeObserver(() => draw()).observe(el);   // (drawn again at its real size)
  return el;
}
const at = (el, c, r, cs = 1, rs = 1) => { el.style.gridColumn = `${c} / span ${cs}`; el.style.gridRow = `${r} / span ${rs}`; return el; };
// the knob mark of a place: its knob on the unit's page (the first page of the patch's keys that holds it)
let knobMap = null;
function knobOf(id) {
  if (!knobMap) {
    knobMap = new Map();
    const titles = [...PART_TABS.flatMap((t) => t.pages), "CYCLE ENV 1/2", "CYCLE ENV 2/2"];
    for (const t of titles) { const pg = pageByTitle(t); if (pg && pg.scope !== "GLOBAL") pg.ids.forEach((x, i) => { if (x >= 0 && !knobMap.has(x)) knobMap.set(x, i + 1); }); }
  }
  return knobMap.get(id) ?? 0;
}
// one place's control: a wide id (a parameter or an extension slot), "g<id>" a shared value, "m42" / "m33" the patch's STEREO WIDTH and BASS MONO, "m64" the chorus's HISS
function fcell(p, id, name) {
  if (id == null) return null;
  if (id === "m42") return menuCell(42, L.MSTG[0], "m:WIDTH", { label: "STEREO WIDTH" });
  if (id === "m33") return menuCell(33, L.MASTER, "m:BMONO", { label: "BASS MONO" });
  if (id === "m64") return L.CHS ? menuCell(64, L.CHS, "m:HISS", { label: "HISS" }) : null;   // (the chorus's HISS, CHORUS K3: MENU setting 64)
  if (typeof id === "string" && id[0] === "g") return globalCell(+id.slice(1));
  if (id === XW_BASE + X.X_STRUM) return xCell(p, X.X_STRUM, { knob: 3, why: (part) => strumWhy(part, app.unit.menu) });   // (item 144: STRUM hides where it cannot act, as on the unit)
  return unitCell(p, "", id, knobOf(id) - 1, name ?? NAMES[id]);
}
const FTIPS = {
  osc1: "The first oscillator: its MODEL and what shapes it under the picture; its tuning, LEVEL and PAN in the third column.",
  osc2: "The second oscillator: its MODEL and what shapes it under the picture; its tuning, LEVEL and PAN in the third column.",
  routing: "LAYOUT: how the two filters and the two DIRT units are wired (the picture). Under it how much of each source goes to TWIN FILTER rather than MULTI FILTER; BLEND mixes the two filters.",
  ampenv: "The volume over a note, and what it moves as well: PITCH, TIMBRE, DIRT B DRIVE. SYNC makes the times of both envelopes note values of the tempo.",
  filterenv: "The second envelope and what it moves. Its depth on the MULTI FILTER's cutoff is on FILTERS.",
  cycle: "A rise and fall that can repeat while the key is held (a source in the MATRIX too). With SYNC on, RISE and FALL are note values of the tempo.",
  lfo1: "LFO 1. LEVEL is its master depth: it scales every amount. Where it goes: LFO DEST, and FILTERS for the cutoffs.",
  lfo2: "LFO 2. LEVEL is its master depth: it scales every amount. Where it goes: LFO DEST, and FILTERS for the cutoffs.",
  lfodest: "Where the two LFOs go: LFO 1 on the left, LFO 2 in the third column. The cutoff depths are on FILTERS.",
  sends: "How much of this patch goes to CHORUS, DELAY and REVERB. MORPH moves these.",
  chorus: "Saved with the patch.", delay: "Saved with the patch.", reverb: "Saved with the patch.",
  arp: "The arpeggiator. The picture: the order the notes of a held chord come in. The steps of its SEQUENCE mode are on COMMON > SEQUENCE.",
};
// a module page (MODULE_PAGES): one card on the Force's grid
function modulePage(p, sub, title, field = true) {
  const spec = MODULE_PAGES[sub], a = spec.a.map((id) => fcell(p, id, spec.names?.[id])), b = spec.b.map((id) => fcell(p, id, spec.names?.[id]));
  const el = card(title, [...a, ...b].filter(Boolean), { bypass: spec.bypass ? `p${p}:${spec.bypass}` : null, tip: FTIPS[sub] ?? "" });
  const g = el.grid; g.className = "fgrid" + (field ? "" : " three");
  g.replaceChildren(at(picEl(p, ...spec.pic), 1, 1, 2, 2));
  [[1, 3], [2, 3], [1, 4], [2, 4]].forEach(([c, r], i) => a[i] && g.append(at(a[i].el, c, r)));
  b.forEach((x, i) => x && g.append(at(x.el, 3, i + 1)));
  if (field) g.append(at(fieldEl(p), 4, 1, 1, 4));
  return el;
}
// a page of a picture and up to twelve places, filled the Force's way: the two columns beside the picture, then the rows under it (ARP, the effects)
const FILL = [[3, 1], [4, 1], [3, 2], [4, 2], [1, 3], [2, 3], [3, 3], [4, 3], [1, 4], [2, 4], [3, 4], [4, 4]];
function fillPage(p, sub, title, pic, ids, opt = {}) {
  const cells = ids.map((id) => fcell(p, id));
  const el = card(title, cells.filter(Boolean), { tip: FTIPS[sub] ?? "", ...opt });
  const g = el.grid; g.className = "fgrid" + (opt.place ? " three" : "");
  g.replaceChildren(at(picEl(p, ...pic), 1, 1, 2, 2));
  cells.forEach((c, i) => c && g.append(at(c.el, ...(opt.place ?? FILL)[i])));
  return el;
}
// a pair page (FILTERS, DIRT): the left unit, the two pictures, the right unit
function pairPage(p, sub) {
  const spec = PAIR_PAGES[sub];
  const side = (s) => {
    const [name, byp] = spec.sides[s], cs = spec.cells.filter(([c]) => (c >> 1) === s).map(([c, r, id]) => [c & 1, r, fcell(p, id)]).filter((x) => x[2]);
    const el = card(name, cs.map((x) => x[2]), { bypass: byp ? `p${p}:${byp}` : null, tip: PAGE_TIPS[name] ?? "" });
    el.grid.className = "fgrid two"; el.grid.replaceChildren(...cs.map(([c, r, x]) => at(x.el, c + 1, r + 1)));
    return el;
  };
  const pics = h("div", { class: "fpairpics" }, ...spec.sides.map(([name, , pic]) => h("div", { class: "fpicbox" }, h("span", { class: "fpicname", text: name }), picEl(p, ...pic))));
  return h("div", { class: "fpair" + (sub === "dirt" ? " short" : "") }, side(0), pics, side(1));
}
// groups side by side (SUB NOISE RING, COMMON): a card a group, its places top to bottom ("pic:<kind>" a picture, "pic" the picture going on)
function groupCard(p, name, items, opt = {}) {
  const cells = [], kids = [];
  items.forEach((it, r) => {
    if (it === "pic") return;
    if (typeof it === "string" && it.startsWith("pic:")) {
      const kind = it.slice(4), span = items[r + 1] === "pic" ? 2 : 1;
      kids.push(at(picEl(p, kind, kind === "noise" ? [191] : [157, 166]), 1, r + 1, opt.cols ?? 1, span)); return;
    }
    const c = fcell(p, it); if (!c) return;
    cells.push(c);
    kids.push(opt.cols === 2 ? at(c.el, (r % 2) + 1, (r >> 1) + 1) : at(c.el, 1, r + 1));
  });
  const el = card(name, cells, { tip: opt.tip ?? PAGE_TIPS[name] ?? "", bypass: opt.bypass ?? null });
  el.grid.className = "fgrid " + (opt.cols === 2 ? "two" : "one"); el.grid.replaceChildren(...kids);
  return el;
}
// a module box of the columns page: its picture small at the left (top: a whole line above, ROUTING's diagram), then its lines; a line: [caption or "", ids];
// a line whose controls are all hidden is not drawn; dest: destination amounts (marked with an arrow)
function lines(p, title, pic, ls, opt = {}) {
  const all = [];
  let el0 = null;
  const lineEls = ls.map((ln) => {
    const segs = Array.isArray(ln[0]) ? ln : [ln], el = h("div", { class: "fline" }), cs = [];
    for (const [cap, ids] of segs) {
      const sc = ids.map((id) => [id, id === null ? { el: h("div", { class: "cell blank" }), disabled: false, blank: true } : opt.names?.[id] ? unitCell(p, "", id, knobOf(id) - 1, opt.names[id]) : fcell(p, id)]).filter((x) => x[1]);
      sc.forEach(([id, c]) => { if (c.blank) { cs.push(c); return; } if (opt.dim) c.opt.dim = true; all.push(c); cs.push(c); if (opt.dest?.includes(id)) c.el.classList.add("dest"); if (PANS.has(id)) c.el.classList.add("pan"); abMark(c, id); if (ARR === "2" && W2.has(id)) c.el.classList.add("w2"); if (ARR === "2" && W3.has(id)) c.el.classList.add("w3"); if (ARR === "2" && WX.has(id)) c.el.classList.add("wx"); });
      const seg = h("div", { class: "fseg" + (cap === "→" ? " to" : "") }, ...(cap ? [h("span", { class: "fcap", text: cap, title: cap === "→" ? "Where it goes: how much it moves each of these" : "" })] : []));
      seg._cells = sc.map((x) => x[1]); el.append(seg);
    }
    return [el, cs];
  });
  const el = card(title, all, { tip: opt.tip ?? FTIPS[opt.sub] ?? PAGE_TIPS[title] ?? "", bypass: opt.bypass ?? null });
  lineEls.forEach(([le]) => [...le.children].forEach((seg) => seg.append(...seg._cells.map((c) => c.el))));   // (after card(): it puts the controls in its own grid first)
  const body = h("div", { class: "flinesbody" + (opt.per === 5 ? " per5" : opt.per === 3 ? " per3" : "") }, ...lineEls.map((x) => x[0]));
  let pe = pic ? picEl(p, pic[0], pic[1]) : null;
  if (pe) pe.classList.add(opt.picTop ? "fpict" : "fpicl");
  if (pe && opt.beside) {
    const bc = opt.beside.map((id) => { const c = fcell(p, id); if (c && ARR === "2" && W3.has(id)) c.el.classList.add("w3"); if (c && ARR === "2" && W2.has(id)) c.el.classList.add("w2"); return c; }).filter(Boolean);
    bc.forEach((c) => all.push(c));
    const col = h("div", { class: "fbeside" });
    el0 = () => col.append(...bc.map((c) => c.el));
    pe = h("div", { class: "fpictrow" }, pe, col);
  }
  el.grid.className = "flines" + (opt.picTop ? " top" : "") + (opt.grow ? " grow" : "");
  if (opt.grow) el.classList.add("grows");
  el.grid.replaceChildren(...(pe && !opt.picEnd ? [pe] : opt.gap ? [h("div", { class: "fpicl gap" })] : []), body);
  if (pe && opt.picEnd) { pe._cells = [{}]; lineEls[lineEls.length - 1][0].append(pe); }   // (the picture at the end of the last line)
  el0?.();   // (LAYOUT and BLEND beside the diagram, after card() took them)
  const upd = () => lineEls.forEach(([le, cs]) => { le.hidden = cs.every((c) => c.disabled || c.blank); [...le.children].forEach((sg) => { sg.hidden = sg._cells.every((c) => c.disabled || c.blank); }); });
  upd.col = building; app.refreshers.add(upd);
  return el;
}
// the grid page (arr 2): drop-downs that take two places, and ones a little wider than their place
const W2 = new Set([10, 78, 92, 84, "g4", 37, 81, 128, 101, 43, 48, 182, 185, 138, 142, "m64"]), W3 = new Set([]), WX = new Set([91, 83, "g24"]);
// the MIXER (owner 2026-11-24): a strip a source (LEVEL, PAN, its A / B balance named BUS), DIRT A / B (LEVEL, PAN, DRY: owner 2026-11-25), the filters (PAN); STEREO WIDTH and BASS MONO have their own STEREO box beside ROUTING (owner: never under the filters)
function mixerBox(p) {
  const S = [["OSC 1", 159, 160, 161], ["OSC 2", 168, 169, 170], ["SUB OSC", 134, 190, 137], ["NOISE", 174, 175, 176], ["RING", 177, 178, 179], ["DIRT A", 184, 183, 96], ["DIRT B", 188, 187, 97], ["MULTI FILTER", null, 180, null], ["TWIN FILTER", null, 181, null]];
  const cells = [], kids = [];
  S.forEach(([name, ...ids], i) => { kids.push(at(h("div", { class: "mxname", text: name }), i + 1, 1)); ids.forEach((id, r) => { const c = id == null ? null : fcell(p, id, AB.has(id) ? "BUS" : name.endsWith("FILTER") ? "PAN" : undefined); if (!c) return; c.opt.dim = true; cells.push(c); if (PANS.has(id)) c.el.classList.add("pan"); abMark(c, id); kids.push([c, i + 1, r + 2]); }); });
  const el = card("", cells, { tip: "The mixer: each source's LEVEL, PAN and its balance between bus A and bus B; DIRT A and DIRT B's LEVEL, PAN and DRY (the clean signal mixed back after the unit); the filters' PAN." });
  el.grid.className = "mxgrid"; el.grid.replaceChildren(...kids.map((k) => (Array.isArray(k) ? at(k[0].el, k[1], k[2]) : k)));
  return el;
}
function modBox(p, k) {
  const m = MODULE_PAGES[k];
  if (ARR === "2") switch (k) {
    case "osc1": return lines(p, "OSC 1", m.pic, [["", [156, 157, 158]], ["", [162, 163, 164]]], { picTop: true });
    case "osc2": return lines(p, "OSC 2", m.pic, [["", [165, 166, 167]], ["", [171, 172, 173]]], { picTop: true });
    case "sub": return lines(p, "SUB OSC", null, [["", [136, 135]]]);
    case "noise": return lines(p, "NOISE", null, [["", [191]]]);
    case "stereo": return lines(p, "", null, [["", ["m42"]], ["", ["m33"]]], { tip: "The patch's stereo picture: STEREO WIDTH, and BASS MONO (below it mono, above it as wide as STEREO WIDTH)." });
    case "routing": return lines(p, "ROUTING", m.pic, [["", [128, 101, 98, 99]]], { picTop: true, sub: k });   // (owner 2026-11-24: LAYOUT and BLEND in one row under the diagram, from the left; the diagram gets the box's width. Owner 2026-11-26: ANALOG DRIFT and ANALOG WARMTH in the same row, beside BLEND, as on the unit's ROUTING page)
    case "mfilter": return lines(p, "MULTI FILTER", PAIR_PAGES.filters.sides[0][2], [["", [47, 48]], ["", [45, 46, 27]], ["", [114, 14, 117]]], { picTop: true, grow: true, bypass: `p${p}:mfilter` });
    case "tfilter": return lines(p, "TWIN FILTER", PAIR_PAGES.filters.sides[1][2], [["", [43, 129]], ["", [106, 25, 130]], ["", [131, 132, 133]]], { picTop: true, grow: true, dim: true, bypass: `p${p}:tfilter` });   // (owner 2026-11-24: its controls greyed while it is OFF, never gone)
    case "dirta": return lines(p, "DIRT A", null, [["", [182, 26]]], { bypass: `p${p}:dirta` });
    case "dirtb": return lines(p, "DIRT B", null, [["", [185, 186]]], { bypass: `p${p}:dirtb` });
    case "ampenv": return lines(p, "AMP ENV", m.pic, [["", [1, 2, 3, 4]], ["", [102, 6, 7, 143]]], { picTop: true, sub: k, dest: [6, 7, 143] });
    case "filterenv": return lines(p, "FILTER ENV", m.pic, [["", [73, 74, 75, 76]], ["", [114, 131, 189, 115]]], { picTop: true, bypass: `p${p}:fenv`, sub: k, dest: [114, 131, 189, 115], names: { 114: "MULTI CUTOFF", 131: "TWIN CUTOFF", 189: "PITCH", 115: "TIMBRE" } });
    case "cycle": return lines(p, "CYCLE ENV", m.pic, [["", [139, 140, 141, 138]], ["", [142, 147, 148, 149]]], { picTop: true, bypass: `p${p}:cycle`, sub: k, dest: [147, 148, 149] });
    case "lfo1": return lines(p, "LFO 1", m.pic, [["", [10, 9, 91, 12]], ["", [92, 11, 93, 153]], ["", [13, 15, 16]]], { picTop: true, bypass: `p${p}:lfo1`, sub: k, dest: [13, 15, 16] });
    case "lfo2": return lines(p, "LFO 2", m.pic, [["", [78, 77, 83, 80]], ["", [84, 79, 85, 154]], ["", [150, 151, 152]]], { picTop: true, bypass: `p${p}:lfo2`, sub: k, dest: [150, 151, 152] });
  }
  switch (k) {
    case "osc1": return lines(p, "OSC 1", m.pic, [["", [156, 162, 163, 164]], ["", [157, 158, 159, 160]]]);
    case "osc2": return lines(p, "OSC 2", m.pic, [["", [165, 171, 172, 173]], ["", [166, 167, 168, 169]]]);
    // (owner 2026-11-23: SUB OSC, NOISE, RING a line each, under the OSCs; LEVEL and PAN in the same places, one under the other)
    case "sub": return lines(p, "SUB OSC", null, [["", [136, 135, 134, 190]]], { gap: true });
    case "noise": return lines(p, "NOISE", null, [["", [191, null, 174, 175]]], { gap: true });
    case "ring": return lines(p, "RING", null, [["", [null, null, 177, 178]]], { gap: true });
    // (owner 2026-11-23: LAYOUT beside the picture it chooses; the filter PANs in their filters; the sources' A / B balances and BLEND under it)
    case "routing": return lines(p, "ROUTING", m.pic, [["", [161, 170, 137, 176, 179]]], { per: 5, picTop: true, beside: [128, 101], sub: k });   // (SUB BAL, owner 2026-11-23)
    // (owner 2026-11-23: lines of three under a bigger picture: the kind, the frequency, what moves it)
    case "mfilter": return lines(p, "MULTI FILTER", PAIR_PAGES.filters.sides[0][2], [["", [47, 48, 180]], ["", [45, 46, 27]], ["", [114, 14, 117]]], { per: 3, picTop: true, grow: true, bypass: `p${p}:mfilter` });
    case "tfilter": return lines(p, "TWIN FILTER", PAIR_PAGES.filters.sides[1][2], [["", [43, 129, 181]], ["", [106, 25, 130]], ["", [131, 132, 133]]], { per: 3, picTop: true, grow: true, bypass: `p${p}:tfilter` });
    case "dirta": return lines(p, "DIRT A", null, ARR === "2" ? [["", [182, 26]], ["", [184, 183]]] : [["", [182, 26, 184, 183]]], { bypass: `p${p}:dirta` });
    case "dirtb": return lines(p, "DIRT B", null, ARR === "2" ? [["", [185, 186]], ["", [188, 187]]] : [["", [185, 186, 188, 187]]], { bypass: `p${p}:dirtb` });
    case "ampenv": return lines(p, "AMP ENV", m.pic, [["", [1, 2, 3, 4]], [["", [102]], ["→", [6, 7, 143]]]], { sub: k, dest: [6, 7, 143] });
    case "filterenv": return lines(p, "FILTER ENV", m.pic, [["", [73, 74, 75, 76]], ["→", [114, 131, 189, 115]]], { bypass: `p${p}:fenv`, sub: k, dest: [114, 131, 189, 115], names: { 114: "MULTI CUTOFF", 131: "TWIN CUTOFF", 189: "PITCH", 115: "TIMBRE" } });   // (owner 2026-11-23: the unit's FILTER ENV DEST)
    case "cycle": return lines(p, "CYCLE ENV", m.pic, [["", [139, 140, 141, 138]], [["", [142]], ["→", [147, 148, 149]]]], { bypass: `p${p}:cycle`, sub: k, dest: [147, 148, 149] });
    case "lfo1": return lines(p, "LFO 1", m.pic, [["", [10, 9, 91, 12]], ["", [92, 11, 93, 153]], ["→", [13, 15, 16]]], { bypass: `p${p}:lfo1`, sub: k, dest: [13, 15, 16] });
    case "lfo2": return lines(p, "LFO 2", m.pic, [["", [78, 77, 83, 80]], ["", [84, 79, 85, 154]], ["→", [150, 151, 152]]], { bypass: `p${p}:lfo2`, sub: k, dest: [150, 151, 152] });
    // (owner 2026-11-23: the effects have no pictures)
    case "chorus": return lines(p, "CHORUS", null, [["", [34, "g10", "g11", "m64"]]], { names: { 34: "MIX" }, bypass: "bus:chorus", sub: k });
    case "delay": return lines(p, "DELAY", null, [["", [35, "g15", "g4", "g5"]], ["", ["g6", "g25", "g12", "g13"]]], { names: { 35: "MIX" }, bypass: "bus:delay", sub: k });
    case "reverb": return lines(p, "REVERB", null, [["", [36, "g24", "g8", "g9", "g21"]]], { per: 5, names: { 36: "MIX" }, bypass: "bus:reverb", sub: k });
    case "common": return lines(p, "", null, [[["VOICE", [37, 42]], ["", [41, 38]]], [["CHORD", [81, 82, 155]], ["", [28]], ["", [100]]]],   // (owner 2026-12-02: BASS GUARD after TRANSPOSE: the VOICE line holds five places in MONO already, the CHORD line has the room)   // (GLIDE MODE and GLIDE name themselves, no GLIDE caption over RATE / TIME; five places a line, the most each line can show: MONO / LEGATO with PRIORITY and RATE / TIME, a CHORD with STRUM; STEREO WIDTH and BASS MONO are in the MIXER)
      { tip: "How the patch plays its notes, how they glide, the chord one key plays (TYPE and VOICING belong to the part, STRUM is saved with the patch), and its TRANSPOSE." });
  }
  return h("div");
}
// the one page's cards: the places flow left to right in n columns, two rows; pics first: [kind, ids, columns, rows]; span: an id that takes two columns
function flowCard(p, title, n, pics, ids, opt = {}) {
  const cells = ids.map((id) => [id, opt.names?.[id] ? unitCell(p, "", id, knobOf(id) - 1, opt.names[id]) : fcell(p, id)]).filter((x) => x[1]);
  const el = card(title, cells.map((x) => x[1]), { tip: opt.tip ?? PAGE_TIPS[title] ?? "", bypass: opt.bypass ?? null });
  const g = el.grid; g.className = "fgrid flow" + (opt.down ? " down" : ""); g.style.setProperty("--n", n);
  const sp = (e, cs, rs) => { e.style.gridColumn = `span ${cs}`; e.style.gridRow = `span ${rs}`; return e; };
  g.replaceChildren(...pics.map(([k, pids, cs, rs]) => sp(picEl(p, k, pids), cs, rs)), ...cells.map(([id, c]) => { if (opt.dest?.includes(id)) c.el.classList.add("dest"); return id === opt.span ? sp(c.el, 2, 1) : c.el; }));
  if (opt.fit) {   // as many columns as the shown places need in two rows (a hidden place leaves no hole); the page takes that share of its row
    const slots = pics.reduce((t, [, , cs, rs]) => t + cs * rs, 0);
    let last = 0;
    let wide = null;
    const fit = () => {
      const vis = cells.filter(([, c]) => !c.disabled), rows = opt.rows ?? 2, k = Math.max(1, Math.ceil((slots + vis.length) / rows));
      // an odd count would leave a hole: the first shown drop-down (or switch) takes two places instead (owner 2026-11-23: no holes)
      const odd = rows === 2 && (slots + vis.length) % 2 === 1 && !opt.down;
      const w2 = odd ? (vis.find(([, c]) => c.el.querySelector("select, .segs")) ?? vis[0])?.[1].el ?? null : null;
      if (w2 !== wide) { if (wide && !wide.dataset.span) wide.style.gridColumn = ""; if (w2) w2.style.gridColumn = "span 2"; wide = w2; }
      if (k === last) return; last = k;
      g.style.setProperty("--n", k); const w = k + (opt.extra ?? 0); el.style.flex = `${w} 1 0`; const pg = el.parentElement?.classList.contains("fpage") ? el.parentElement : null; if (pg) pg.style.flex = `${w} 1 0`; };
    fit.col = building; app.refreshers.add(fit);
  }
  return el;
}
function flowPage(p, sub, title) {
  const m = MODULE_PAGES[sub];
  if (sub === "lfo1" || sub === "lfo2") {   // the LFO's destination amounts (the unit's LFO DEST page) at the end of its own card
    const dst = sub === "lfo1" ? MODULE_PAGES.lfodest.a.filter((x) => x != null) : MODULE_PAGES.lfodest.b.filter((x) => x != null);
    return flowCard(p, title, 6, [[...m.pic, 1, 1]], [...m.a, ...m.b, ...dst], { bypass: `p${p}:${m.bypass}`, tip: FTIPS[sub] ?? "", fit: true, down: true, dest: dst });
  }
  if (m) return flowCard(p, title, sub === "lfodest" ? 4 : 5, [[...m.pic, sub === "routing" ? 2 : 1, sub === "routing" ? 1 : 2]], [...m.a, ...m.b], { bypass: m.bypass ? `p${p}:${m.bypass}` : null, tip: FTIPS[sub] ?? "", fit: true, extra: sub === "lfodest" ? 0.4 : 0 });   // (LFO DEST: MULTI FILTER PAN needs a little more)
  if (PAIR_PAGES[sub]) {
    const spec = PAIR_PAGES[sub], n = sub === "dirt" ? 2 : 4;
    const side = (s) => { const [name, byp] = spec.sides[s];
      const ids = spec.cells.filter(([c]) => (c >> 1) === s).sort((x, y) => x[1] - y[1] || x[0] - y[0]).map((x) => x[2]);
      return flowCard(p, name, n, [], ids, { bypass: byp ? `p${p}:${byp}` : null, fit: true }); };
    const pics = sub === "dirt" ? null : h("div", { class: "fpairpics" }, ...spec.sides.map(([name, , pic]) => h("div", { class: "fpicbox" }, h("span", { class: "fpicname", text: name }), picEl(p, ...pic))));   // (DIRT: no pictures, owner 2026-11-23)
    const el = h("div", { class: "fpair flowpair" }, side(0), ...(pics ? [pics] : []), side(1)); el.style.setProperty("--n", n); return el;
  }
  if (sub === "snr") return h("div", { class: "fgroups flowgroups" },
    flowCard(p, "SUB OSC", 2, [], [136, 135, 134, 190], { fit: true }), flowCard(p, "NOISE", 2, [], [191, 174, 175], { fit: true }), flowCard(p, "RING", 1, [], [177, 178], { fit: true }));   // (no pictures for NOISE and RING, owner 2026-11-23)
  if (sub === "common")   // one card (owner 2026-11-23: no box for each; PATCH LEVEL only in the PATCH row): VOICE, GLIDE, CHORD, STEREO
    return flowCard(p, "", 10, [], [37, 42, 28, 41, 38, 81, 82, 155, "m42", "m33"], { rows: 1, fit: true, tip: "How the patch plays its notes (MODE, TRANSPOSE), how they glide, the chord one key plays (TYPE and VOICING belong to the part, STRUM is saved with the patch), and the stereo picture (below BASS MONO mono, above it as wide as STEREO WIDTH)." });
  if (sub === "sends") return flowCard(p, "SENDS", 2, [["sends", [34, 35, 36], 1, 1]], [34, 35, 36], { bypass: `p${p}:sends`, tip: FTIPS[sub] ?? "" });
  // (owner 2026-11-23: the effects are not send effects: each holds its own amount; the firmware's MIX change waits, OPEN_LIST G)
  if (sub === "chorus") return flowCard(p, "CHORUS", 2, [["chorus", ["g10", "g11"], 1, 1]], [34, "g10", "g11", "m64"], { names: { 34: "SEND" }, bypass: "bus:chorus", tip: FTIPS[sub] ?? "" });
  if (sub === "delay") return flowCard(p, "DELAY", 5, [["delay", ["g15", "g4", "g5", "g7"], 1, 1]], [35, "g15", "g4", "g5", "g6", "g25", "g12", "g13", "g7"], { names: { 35: "SEND" }, bypass: "bus:delay", tip: FTIPS[sub] ?? "", fit: true });
  if (sub === "reverb") return flowCard(p, "REVERB", 4, [["reverb", ["g24", "g8", "g9"], 1, 1]], [36, "g24", "g8", "g9", "g21"], { names: { 36: "SEND" }, bypass: "bus:reverb", tip: FTIPS[sub] ?? "", fit: true });
  return pageEl(p, sub, title);
}
// one page of a key, without the stereo field (the key's view shows it once)
const SOLO = new Set(["matrix", "seq"]);   // (the big pages: shown on their own)
function pageEl(p, sub, title) {
  if (MODULE_PAGES[sub]) return modulePage(p, sub, title, false);
  if (PAIR_PAGES[sub]) return pairPage(p, sub);
  if (sub === "snr") {
    const [s, n, r] = SNR.map(([name, items]) => groupCard(p, name, items));
    return h("div", { class: "fgroups three" }, at(s, 1, 1), at(n, 2, 1), at(r, 3, 1));
  }
  if (sub === "common") {
    const [voice, glide, chord, stereo] = COMMON.map(([name, items]) => groupCard(p, name, items,
      name === "CHORD" ? { cols: 2, tip: "One key plays a chord. TYPE and VOICING belong to the part; STRUM is saved with the patch." }
        : name === "STEREO" ? { bypass: "m:stereo", tip: "Below BASS MONO the low end in mono, above it the stereo picture as wide as STEREO WIDTH. Saved with the patch." }
          : name === "VOICE" ? { tip: "How the patch plays its notes, and its own loudness (PATCH LEVEL, the same value as in the PATCH block)." } : { tip: "How the notes glide." }));
    return h("div", { class: "fgroups common three" }, at(voice, 1, 1, 1, 2), at(glide, 2, 1), at(stereo, 3, 1), at(chord, 2, 2, 2, 1));
  }
  if (sub === "arp") return fillPage(p, sub, "ARP", ["arp", [17, 19, 20, "g1"]], [17, 87, 86, 23, 18, 20, 22, 24, 19, ID.P_SQNT]);   // (owner 2026-11-24: one swing, TEMPO's: no ARP SWING; the picture swings with TEMPO's)
  if (sub === "sends") return fillPage(p, sub, "SENDS", ["sends", [34, 35, 36]], [34, 35, 36], { bypass: `p${p}:sends` });
  if (sub === "chorus") return fillPage(p, sub, "CHORUS", ["chorus", ["g10", "g11"]], ["g10", "g11", "m64"], { bypass: "bus:chorus" });
  if (sub === "delay") return fillPage(p, sub, "DELAY", ["delay", ["g15", "g4", "g5", "g7"]], ["g15", "g4", "g5", "g6", "g25", "g12", "g13", "g7"], { names: { 35: "SEND" }, bypass: "bus:delay", place: ONE_PAGE ? [[3, 1], [3, 2], [3, 3], [3, 4], [1, 3], [2, 3], [1, 4], [2, 4]] : null });
  if (sub === "reverb") return fillPage(p, sub, "REVERB", ["reverb", ["g24", "g8", "g9"]], ["g24", "g8", "g9", "g21"], { bypass: "bus:reverb" });
  return null;
}
// a key's tab (owner 2026-11-23: compact, more at once): every page of the key side by side, the stereo field once on the right; MATRIX and SEQUENCE on their own
function buildPartTab(p, tab) {
  const u = app.unit, sub = subOf(p), key = forceKey(tab);
  const out = h("div", { class: "tabbody force" + (sub === "matrix" ? " matrix" : "") });
  if ((tab === "fx" || tab === "common" || tab === "sound" || tab === "more") && !u.menu && u.info.menuCount != null) u.readMenu().then(() => app.refresh()).catch(() => {});
  if (key === MORE) {                                  // ARP on top, the roll and its PARAMETER LOCKS under it (MATRIX: its own tab, owner 2026-11-24)
    out.classList.add("more", "rolltab");
    // TEMPO at the ARP's right (owner 2026-11-24: with the sequencer and the arp, as on the unit, where it is SEQ's page after STEP); the instrument's, not the patch's
    const tempo = h("div", { class: "fpage tempo" }, card("TEMPO", [2, 0, 1].map((id) => globalCell(id)), { cls: "tempo", tip: "Where the tempo comes from, the tempo and the swing of the whole instrument (not stored with the patch)." }));
    out.append(h("div", { class: "fkey fone moretop" }, h("div", { class: "fband" }, h("div", { class: "fpage arp", dataset: { sub: "arp" } }, pageEl(p, "arp", "ARP")), tempo)));
    const low = h("div", { class: "morelow" }, buildRollTab(p));   // the roll, its PARAMETER LOCKS at its right
    if (u.hasLocks) {
      out.classList.add("withlocks");
      const v = createLocksView(app, p, { say });
      v.refresh.col = building; app.refreshers.add(v.refresh);
      low.append(h("div", { class: "lockstab seqlocks" }, v.el));
    }
    out.append(low);
  } else if (sub === "matrix") out.append(matrixList(p));
  else if (sub === "seq") {                            // SEQUENCE: the piano roll, the PARAMETER LOCKS under it (owner 2026-11-22)
    out.classList.add("rolltab");
    out.append(buildRollTab(p));
    if (u.hasLocks) {
      out.classList.add("withlocks");
      const v = createLocksView(app, p, { say });
      v.refresh.col = building; app.refreshers.add(v.refresh);
      out.append(h("div", { class: "lockstab seqlocks" }, v.el));
    }
  } else if (key === SOUND && ARRS[ARR]) {
    const sec = ([name, mods]) => h("section", { class: "fsec2" + (mods.length === 1 && !Array.isArray(mods[0]) ? " single" : ""), "aria-label": name }, h("div", { class: "fsec2name", text: name }),
      ...mods.map((k) => (Array.isArray(k) ? h("div", { class: "fside n" + k.length + (String(k[0]).startsWith("dirt") && k.length === 2 ? " lane" : "") }, ...k.map((x) => (Array.isArray(x) ? h("div", { class: "fstack" }, ...x.map((y) => modBox(p, y))) : modBox(p, x)))) : k === "mixer" ? mixerBox(p) : k === "field" ? fieldBox(p) : modBox(p, k))));
    const bandsEl = h("div", ARR === "2" ? { class: "gpage" } : { class: "fbands", dataset: { arr: ARR } }, ...ARRS[ARR].map((b) => { const el = h("div", { class: ARR === "2" ? "gband" : "fkey fone fcols fband" }, ...b.cols.map((secs) => h("div", { class: "fcolumn" }, ...secs.map((x) => (x.row ? h("div", { class: "frow" }, ...x.row.map(sec)) : sec(x)))))); el.style.gridTemplateColumns = b.fr; el.style.flex = b.flex ?? "1 1 auto"; return el; }));
    if (ARR === "2") {   // the places' names in Title Case, the short forms in capitals (owner 2026-11-24: "Filter ENV Depth", not "Filter env depth")
      const KEEP = { lfo: "LFO", osc: "OSC", env: "ENV", mod: "MOD", res: "RES", fx: "FX", eq: "EQ", oct: "OCT", midi: "MIDI", a: "A", b: "B" };
      const nice = (t) => t.toLowerCase().split(" ").map((x) => KEEP[x] ?? (x ? x[0].toUpperCase() + x.slice(1) : x)).join(" ");
      const fix = () => bandsEl.querySelectorAll(".lab").forEach((l) => { const n = [...l.childNodes].reverse().find((x) => x.nodeType === 3 && x.nodeValue.trim()); if (n) { const t = nice(n.nodeValue); if (t !== n.nodeValue) n.nodeValue = t; } });
      // a name wider than its place is drawn a little smaller, same face and weight (owner 2026-11-24: "Filter ENV Depth" did not fit; his font rule C3), never under 9 px
      let fq = 0;
      const fitLabs = () => { if (fq) return; fq = requestAnimationFrame(() => { fq = 0; if (!bandsEl.isConnected) return;
        for (const l of bandsEl.querySelectorAll(".cell > .top > .lab, .mxname")) {
          if (!l.offsetParent) continue;
          l.style.fontSize = ""; l.style.letterSpacing = "";
          const cl = l.closest(".cell"), card = l.closest(".card"), cs = card && getComputedStyle(card);
          let room = (cl ?? l).clientWidth - 8;   // (4 px each side, so two neighbours never touch)
          if (!cl && card) { const cr = card.getBoundingClientRect(), lr = l.getBoundingClientRect(), z0 = parseFloat(getComputedStyle(l.closest(".tabbody") ?? l).zoom || 1) || 1; room = Math.min(room, (cr.right - parseFloat(cs.paddingRight) - (lr.left + lr.right) / 2) * 2 / z0 - 4); }   // (a MIXER name: inside the box's padding too)
          const r = document.createRange(); r.selectNodeContents(l);
          const z = parseFloat(getComputedStyle(l.closest(".tabbody") ?? l).zoom || 1) || 1, w = r.getBoundingClientRect().width / z;
          if (room > 0 && w > room) { const fs = parseFloat(getComputedStyle(l).fontSize); l.style.fontSize = Math.max(9, Math.floor(fs * room / w * 10) / 10) + "px"; }
        }
        // the names of one line (and the MIXER's column names) keep one size: the smallest any of them needed
        const groups = [[...bandsEl.querySelectorAll(".mxname")], ...[...bandsEl.querySelectorAll(".fline")].map((ln) => [...ln.querySelectorAll(".cell > .top > .lab")])];
        for (const g of groups) { const sz = g.filter((l) => l.style.fontSize).map((l) => parseFloat(l.style.fontSize)); if (sz.length) { const m = Math.min(...sz) + "px"; g.forEach((l) => { l.style.fontSize = m; }); } }
        }); };
      fix(); fitLabs(); new MutationObserver(() => { fix(); fitLabs(); }).observe(bandsEl, { childList: true, subtree: true }); addEventListener("resize", fitLabs);
    }
    out.append(bandsEl);
  } else if (key === SOUND) {
    out.append(h("div", { class: "fkey fone fcols" }, ...COLUMNS.map((secs) => h("div", { class: "fcolumn" }, ...secs.map(([name, mods]) =>
      h("section", { class: "fsec2" + (mods.length === 1 ? " single" : ""), "aria-label": name }, h("div", { class: "fsec2name", text: name }),
        ...mods.map((k) => (Array.isArray(k) ? h("div", { class: "fside" }, ...k.map((x) => modBox(p, x))) : k === "field" ? fieldBox(p) : modBox(p, k)))))))));
  } else {
    const pages = h("div", { class: "fpages" + (key?.key === "mod" ? " three" : "") });
    for (const [k, lab] of (key?.subs ?? []).filter(([k]) => !SOLO.has(k))) {
      const el = pageEl(p, k, lab); if (!el) continue;
      pages.append(h("div", { class: "fpage " + k, dataset: { sub: k } }, el));
    }
    out.append(h("div", { class: "fkey" }, pages, fieldEl(p)));
  }
  return out;
}
// ---- the piano roll (roll.js: model, undo, live writes; rollview.js: the picture). One PatternStore per part, shared by the tab and the full-width overlay.
function getStore(p) {
  if (!app.stores[p] || app.stores[p].unit !== app.unit) app.stores[p] = new PatternStore(app.unit, p);
  return app.stores[p];
}
// a cell of the roll's own toolbar: the view refreshes it (not app.cells); inertFn: the roll's hide rule for the controls that do not apply in the arp's SEQ mode
const rollCell = (p) => (id, inertFn) => new Cell({
  desc: () => longDesc(descOf(app.unit.parts[p], id), id), value: () => app.unit.parts[p].p[id], set: (v) => edit(p, id, v),   // (T0229: LENGTH, DIVISION, SWING, GATE: the editor's names, R6)
  inert: () => (inertFn ? inertFn() : inertReason(app.unit.parts[p], id)), tip: (d) => tipOf(id, d), whyText,
});
function rollView(p, extra) {
  return createRollView(app, p, { store: getStore(p), cell: rollCell(p), say, ...extra });
}
function buildRollTab(p) {
  app.rollViews[p]?.destroy(); if (app.rollViews[p]) app.refreshers.delete(app.rollViews[p].refresh);
  const v = rollView(p, { onExpand: openOverlay });
  app.rollViews[p] = v; app.refreshers.add(v.refresh = v.refresh.bind(v));
  return v.el;
}
function dropRollViews() {
  app.rollViews.forEach((v) => { if (v) { v.destroy(); app.refreshers.delete(v.refresh); } });
  app.rollViews = [];
}
// the full-width roll, over the columns (they cannot be used while it is open)
const KNOWN = ["--bg", "--fg", "--dim", "--line", "--panel", "--acc", "--accfg", "--page", "--warn", "--ok"];
function themeInto(el, p) { const src = app.cols[p]?.col.style; if (src) for (const k of KNOWN) { const v = src.getPropertyValue(k); if (v) el.style.setProperty(k, v); } }
function placeOverlay() {
  const ov = app.overlay; if (!ov) return;
  const r = $("main").getBoundingClientRect();
  Object.assign(ov.el.style, { left: r.left + "px", top: r.top + "px", width: r.width + "px", height: r.height + "px" });
}
function openOverlay(p = 0, mode) {
  if (!app.unit) return;
  closeOverlay(true);
  const views = [], el = h("div", { class: "rolloverlay", role: "region", "aria-label": "Piano roll, full width" });
  const ov = app.overlay = { el, views, mode: String(p) };
  const body = h("div", { class: "ovbody" });
  const build = (m) => {
    ov.mode = m;
    views.splice(0).forEach((v) => { v.destroy(); app.refreshers.delete(v.refresh); });
    clear(body);
    const parts = [Math.min(+m, app.unit.nparts - 1)];
    body.dataset.both = "false";
    for (const q of parts) {
      const v = rollView(q, { wide: true, compact: parts.length > 1, onClose: () => closeOverlay() });
      app.refreshers.add(v.refresh = v.refresh.bind(v)); views.push(v);
      const pane = h("section", { class: "ovpane", "aria-label": `Part ${q + 1}` }, h("div", { class: "ovtitle" }, h("b", { text: `${PN(q)}` }), h("span", { class: "small", text: patchLabel(q) })), v.el);
      themeInto(pane, q); body.append(pane);
    }
    views.forEach((v) => v.attach());
    views[0]?.focus();
  };
  el.append(h("div", { class: "ovhead" }, h("b", { text: "SEQ" }), h("span", { class: "tg", role: "group", "aria-label": "Part" })), body);
  document.body.append(el); placeOverlay(); $("main").inert = true;
  build("0");   // (L/RRY: one part)
  refreshAll();
}
function closeOverlay(quiet) {
  const ov = app.overlay; if (!ov) return;
  ov.views.forEach((v) => { v.destroy(); app.refreshers.delete(v.refresh); });
  ov.el.remove(); app.overlay = null; $("main").inert = false;
  if (!quiet) {
    refreshAll();
    app.cols.slice(0, 2).forEach((c) => c?.col.querySelector(".roll .rgrid")?.focus());
  }
}
app.edit = edit; app.openOverlay = openOverlay; app.closeOverlay = closeOverlay;
document.addEventListener("keydown", (ev) => { if (app.overlay && ev.key === "Escape" && !ev.defaultPrevented) { ev.preventDefault(); closeOverlay(); } });
window.addEventListener("resize", placeOverlay);
// ---- the modulation matrix (T0229, owner): ONE list, slots 1 to 8 always (the editor does not mirror the unit's packing or its two pages); a head line names the
// three columns, the rows carry no labels. The drop-downs have group headings and the readable names of MATRIX_LIST_PREVIEW.md (labels.js MATRIX_GROUPS, VALUE_NAMES)
function matrixDstName(part, v) { return matrixDstFull(part, v, app.unit?.g); }   // (labels.js: the unit's full names, by the oscillators' MODEL)
app.matrixDstName = matrixDstName;
// the MATRIX in two columns (slots 1-6, 7-12), each under its own heading line (the ARP · MATRIX · SEQUENCE tab)
function twoCols(m) { const hd = m.querySelector(".mhead"), five = m.querySelector('.mrow[data-slot="7"]'); if (hd && five) five.before(hd.cloneNode(true)); m.classList.add("two"); return m; }   // (owner 2026-12-01: 12 slots, 1-6 and 7-12)
function matrixList(p) {
  const u = app.unit, part = () => u.parts[p];
  const rows = [];
  for (const s of matrixSlots(pageByTitle("MATRIX", "LFO"))) {   // (owner 2026-11-24: the unit has one MATRIX page; its 12 slots since 2026-12-01)
    const cs = reg(new Cell({
      desc: () => longDesc(descOf(part(), s.src), s.src), value: () => part().p[s.src], set: (v) => edit(p, s.src, v), inert: () => null,
      tip: (d) => tipOf(s.src, d), groups: MATRIX_GROUPS.src,
    }, { bare: true }));
    const cd = reg(new Cell({
      desc: () => longDesc(descOf(part(), s.dst), s.dst), value: () => part().p[s.dst], set: (v) => edit(p, s.dst, v),
      inert: () => dstWhy(part(), part().p[s.dst], u.g), whyText, optLabel: (v) => { const n = matrixDstName(part(), v), w = GROUP_WORD[v]; return w && n.startsWith(w) ? n.slice(w.length) : n; }, optHidden: (v) => !dstOffered(part(), v, u.g), groups: MATRIX_GROUPS.dst,
      tip: (d) => tipOf(s.dst, d),
    }, { soft: true, bare: true }));
    const ca = partCell(p, s.amt, { bare: true });
    // 1.1 (owner, the approved MATRIX page): the category in small letters above the full item name; category and item are the drop-down's group heading and entry
    const catOf = (groups, v) => groups.find(([hd, vs]) => hd && vs.includes(v))?.[0] ?? "";
    const scat = h("span", { class: "mcat" }), dcat = h("span", { class: "mcat" });
    addRef(p, () => { scat.textContent = catOf(MATRIX_GROUPS.src, part().p[s.src]); dcat.textContent = catOf(MATRIX_GROUPS.dst, part().p[s.dst]); });
    rows.push(h("div", { class: "mrow", dataset: { slot: s.n } }, h("span", { class: "mn", text: String(s.n) }), h("div", { class: "mcol" }, scat, cs.el), h("div", { class: "mcol" }, dcat, cd.el), ca.el));
  }
  const km = (n) => h("span", { class: "km", text: String(n) });
  return h("section", { class: "card matrix", "aria-label": `Part ${p + 1} MOD matrix` },
    h("div", { class: "mrow mhead", "aria-hidden": "true" }, h("span", { class: "mn" }, km(1), "SLOT"), h("span", {}, km(2), "SOURCE"), h("span", {}, km(3), "DESTINATION"), h("span", {}, km(4), "AMOUNT")), rows);
}

// ---- the global column
function buildGlobalTab(wrap) {
  const tab = app.gtab;
  if (tab === "midi") buildMidi(app, wrap, globalCell, card);
  else if (tab === "midimap") buildMidiMap(app, wrap, card);
  else if (tab === "patches") {                        // the patch list, its columns close together, and the PATTERNS beside it (owner 2026-11-24)
    const a = h("div", { class: "libcol plib" }), b = h("div", { class: "libcol tlib" }, h("div", { class: "libname", text: "PATTERNS" }));
    buildPatches(app, a); buildPatterns(app, b);
    wrap.append(h("div", { class: "libpage" }, a, b));
  }
  else if (tab === "patterns") buildPatterns(app, wrap);
  else if (tab === "settings") {                       // (the effects are the patch's, on its FX tab; TEMPO is on ARP · SEQUENCE since 2026-11-24)
    buildSettings(app, wrap, card);
  }
}

// ---- a column (0.2.25 layout round, owner; T0229): PART n and Undo; the MIXER block (LEVEL, PAN, MUTE: the player's, not the patch's); the PATCH block
// (PATCH | #83 TINE ROOM, CATEGORY at the right; PATCH LEVEL, Browse..., Init...); then the tab strip and the body of the tab
function btnCell(...kids) { return h("div", { class: "cell btncell" }, h("div", { class: "top" }, h("span", { class: "lab", text: " " })), h("div", { class: "prow" }, kids)); }
// MORPH in the patch row (owner 2026-11-24): the unit's own fader, A and B at its ends, the position, and where an edit goes. As the unit's header capsule (ui_draw.c head_ab_b):
// A is lit everywhere below the B end, B only at 127; edits below 127 change A (the patch), at 127 they are set in B by hand. Hidden on a unit that cannot move the fader from the editor.
function morphCell() {
  const u = () => app.unit, go = (f) => guardWrite(() => u().writeMorph(f));
  const endA = h("button", { type: "button", class: "mend", text: "A", title: "End A: the fader to 0. End A is the patch as saved; edits change it.", onclick: () => go(0) });
  const endB = h("button", { type: "button", class: "mend", text: "B", title: "End B: the fader to 127. Edits at the B end are set in B by hand and kept there.", onclick: () => go(127) });
  const fill = h("div", { class: "fill" });
  const input = h("input", { type: "range", min: 0, max: 127, step: 1, "aria-label": "MORPH", oninput: (e) => go(+e.target.value) });
  const val = h("span", { class: "val" }), where = h("em");
  const el = h("div", { class: "cell morphcell", title: "MORPH: the unit's fader from End A (the patch) to End B. Below the B end you hear the blend and your edits change A; at the B end they are set in B." },
    h("span", { class: "lab", text: "MORPH", ondblclick: () => go(0) }), endA, h("div", { class: "slider" }, h("div", { class: "track" }, fill), input), endB,
    h("span", { class: "right" }, val), h("span", { class: "where" }, "edits: ", where));
  const upd = () => {
    const f = u()?.fader;
    el.hidden = f == null;
    if (f == null) return;
    const b = f >= 127;
    if (document.activeElement !== input || !pointerHeld) input.value = f;
    fill.style.left = "0"; fill.style.width = `${(f / 127) * 100}%`;
    val.textContent = String(f); where.textContent = b ? "B" : "A";
    endA.classList.toggle("on", !b); endB.classList.toggle("on", b);
    input.disabled = endA.disabled = endB.disabled = !u().writable;
  };
  upd.col = "head"; app.refreshers.add(upd); upd();
  return el;
}
function buildColumn(p) {
  const u = app.unit, part = u.parts[p], col = h("section", { class: "col part", "aria-label": `Part ${p + 1}`, dataset: { part: p } });
  const sel = h("span", { class: "seldot", title: "This is the part the unit has selected (ALGORITHM)" });
  const snd = h("span", { class: "pname" }), cat = h("span", { class: "pcat" });
  // the CURRENT patch in a box of its own (1.1, owner item 11): arrows step the slots, the NUMBER can be typed (click, write 5, Enter), the NAME next to it
  const num = h("button", { type: "button", class: "pnum", title: "Patch number: click, type 1 to 128, press Enter", onclick: () => typePatch(p) });
  const stepB = (d) => h("button", { type: "button", class: "step " + (d < 0 ? "prev" : "next"), "aria-label": d < 0 ? "Previous patch" : "Next patch", title: d < 0 ? "Previous patch (the slot before)" : "Next patch (the slot after)", onclick: () => stepPatch(p, d) });
  const curPatch = h("div", { class: "curpatch", "aria-label": `${PN(p)} current patch` }, stepB(-1), num, snd, stepB(1));
  const undoBtn = h("button", { class: "ghost small", text: "Undo", title: `Undo the last edit of ${PN(p)} (Ctrl+Z or Cmd+Z: the last edit of any part)`, onclick: () => doUndo(p) });
  const prev = building; building = "head";
  // (owner 2026-11-23: L/RRY plays one patch: no MIXER block, no MIXER LEVEL, no MUTE; PAN sits in the PATCH block)
  const patch = h("section", { class: "block patchblock", "aria-label": `Part ${p + 1} patch` }, h("h3", {}, h("span", { class: "ttl", text: "PATCH" }), h("span", { class: "grow" }), cat),
    h("div", { class: "hgrid pgrid2" }, curPatch,
      btnCell(
        h("button", { class: "ghost small", text: "Browse...", title: "Browse the unit's 128 patch slots and recall one (the PATCHES tab)", onclick: () => { app.target = p; setGlobalTab("patches", true); } }),
        h("button", { class: "ghost small", text: "Init...", title: "Init patch: the basic sound, every common setting at its default (on the unit: SAVE > TOOLS > INIT SOUND)", onclick: () => initPatch(p) })),
      partCell(p, ID.P_TRIM).el, (() => { const e = partCell(p, ID.P_PAN).el; e.classList.add("pan"); return e; })(), morphCell()));   // (owner 2026-11-24: MORPH after PAN)
  building = prev;
  const head = h("div", { class: "colhead" }, h("div", { class: "rowhead one" }, sel, patch, undoBtn));   // (owner 2026-11-23: the PATCH block, the MIXER line and Undo share one row)
  const updUndo = () => { undoBtn.disabled = !app.undo.canUndo(p); }; updUndo.col = "head"; app.refreshers.add(updUndo);
  const strip = h("nav", { class: "tabs", role: "tablist", "aria-label": `Part ${p + 1} tabs` });
  const body = h("div", { class: "colbody" });
  if (ONE_PAGE) col.classList.add("onepage");   // (owner 2026-11-23: the tabs on their own line, joined to the page they switch)
  col.append(head, strip, body);
  app.cols[p] = { col, body, strip, sel, snd, cat, num };
  col.addEventListener("pointerdown", () => setActive(p), true);
  // a patch file or a slot dropped on the part: it is loaded into this part, live, and not saved anywhere
  dropZone(col, { accept: (e) => hasFiles(e) || hasSlot(e), onDrop: async (e) => {
    if (hasFiles(e)) { for (const f of filesOf(e)) await handleFile(app, f, { part: p }); return; }
    const slot = slotOf(e); if (slot == null) return;
    try { app.say(`Loading slot #${slot + 1} into ${PN(p)} ...`); await u.loadSlot(p, slot); u.parts[p].name = u.slots?.[slot]?.name ?? null; app.refresh(); app.say(`#${slot + 1} ${u.slots?.[slot]?.name ?? ""} is loaded in ${PN(p)} (not saved).`, "good"); } catch (err) { app.fail(err); }
  } });
  return col;
}
// the GLOBAL column (T0229): no head of its own; its tab strip is its first line, DRY at the strip's right end; CLOCK is the first card of the GLOBAL tab
function buildGlobalColumn() {
  const col = h("section", { class: "col glob", "aria-label": "Global" });
  const prev = building; building = "head";
  const dry = bypassButton("dry", "DRY");
  building = prev;
  const strip = h("nav", { class: "tabs", role: "tablist", "aria-label": "Global tabs" });
  const body = h("div", { class: "colbody" });
  col.append(strip, body);
  app.cols[2] = { col, body, strip, dry };
  // a patch file dropped anywhere on the GLOBAL column goes to the library (the PATCHES tab takes it itself)
  dropZone(col, { accept: hasFiles, onDrop: async (e) => { for (const f of filesOf(e)) await handleFile(app, f, { start: app.patchStart ?? 0 }); } });
  return col;
}
async function initPatch(p) {
  const u = app.unit; if (!u) return;
  if (!(await ask(`Init patch: ${PN(p)}`, [`${PN(p)} gets its basic sound: every sound setting at its default. PAN, the arpeggiator and the pattern stay. Nothing is saved; this is not undoable.`], "Init patch"))) return;
  await app.run(`Init ${PN(p)}`, async () => { await u.initSound(p); app.undo.forget(p); });
  app.refresh();
}
// ---- the current patch box (1.1): step with the arrows, type the number
async function loadPatchSlot(p, slot) {
  const u = app.unit; if (!u) return;
  await app.run(`Loading #${slot + 1} into ${PN(p)}`, async () => {
    if (!u.slots) await u.listSlots();
    await u.loadSlot(p, slot); u.parts[p].name = u.slots?.[slot]?.name ?? null;
  });
  app.refresh();
}
function stepPatch(p, d) {
  const u = app.unit; if (!u) return;
  const n = u.slots?.length ?? 128, k = u.parts[p].slot;
  return loadPatchSlot(p, ((k == null ? (d > 0 ? 0 : n - 1) : k + d) % n + n) % n);
}
function typePatch(p) {
  const c = app.cols[p], u = app.unit; if (!c || !u || c.numEditing) return;
  const inp = h("input", { type: "text", class: "valin pnin", inputmode: "numeric", "aria-label": "Patch number 1 to 128", value: String((u.parts[p].slot ?? 0) + 1) });
  c.numEditing = true; c.num.replaceChildren(inp); inp.focus(); inp.select();
  let done = false;
  const end = (commit) => {
    if (done) return; done = true; c.numEditing = false;
    const n = parseInt(inp.value, 10), max = u.slots?.length ?? 128;
    inp.remove(); app.refresh();
    if (commit && n >= 1 && n <= max && n - 1 !== u.parts[p].slot) loadPatchSlot(p, n - 1);
  };
  inp.addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); end(true); } else if (e.key === "Escape") { e.preventDefault(); end(false); } e.stopPropagation(); });
  inp.addEventListener("blur", () => end(true));
}
// "#12 FOLD BASS": the slot's number when the editor knows it, then the name; a sound recalled on the unit (the protocol does not report the slot): "#--  ON THE UNIT"
function patchLabel(p) {
  const part = app.unit.parts[p], k = part.slot;
  if (k != null) return `#${k + 1} ${soundName(p)}`;
  return part.fromUnit && !part.name ? "#--  ON THE UNIT" : soundName(p);
}
function soundName(p) {
  const part = app.unit.parts[p];
  if (part.name) return part.name;
  if (part.fromUnit) return "ON THE UNIT";
  const s = L.SOUNDS?.[part.preset];
  return s ? s[0] : "INIT";
}
// ---- tabs (T0229: one line always)
// 1.1 (owner, 2026-10-25): the PARAMETER LOCKS tab sits after SEQ, for a unit that has the locks (INFO tag 4C); it is the editor's own tab (layout.js knows the page as NOT_EDITABLE)
const tabsOf = (i) => (i === 2 ? GROUPS[groupOf(app.gtab)].map((k) => GLOBAL_TABS.find((t) => t.key === k)).filter(Boolean) : ONE_PAGE ? [SOUND, MATRIXT, MORE, ...GTABS] : partTabs());   // (2026-11-22: the PARAMETER LOCKS are on the SEQ tab, under the roll)
const tabKey = (i) => (i === 2 ? app.gtab : ONE_PAGE && app.view === "global" ? groupOf(app.gtab) : app.tabs[i]);
function renderStrip(i) {
  const c = app.cols[i]; if (!c) return;
  c.stripSig = i < 2 ? tabsOf(i).map((t) => t.key).join() : "";
  clear(c.strip).append(...(i === 2 && tabsOf(i).length < 2 ? [] : tabsOf(i)).map((t) => h("button", { role: "tab", class: "tab", "aria-selected": String(t.key === tabKey(i)), tabindex: t.key === tabKey(i) ? 0 : -1, dataset: { key: t.key }, text: TAB[t.key] ?? t.label,
    onclick: () => (i === 2 ? setGlobalTab(t.key) : t.glob ? setGlobalTab(groupOf(app.gtab) === t.key ? app.gtab : t.key, true) : setPartTab(i, t.key)) })));
  if (i === 2) c.strip.append(h("span", { class: "grow" }), c.dry);
  else if (ONE_PAGE) { const t = c.strip.querySelector('[data-key="more"]'); if (t) t.title = rollTabTip(i); }   // (the roll's tab says what its steps are now: the arp's SEQ mode, SEQ OFF)
  else if (!ONE_PAGE) {   // (owner 2026-11-23: MATRIX and SEQUENCE, the pages that open on their own, next to their key in this strip: pressed again, the key's pages come back)
    const key = forceKey(tabKey(i)), sub = subOf(i), back = key?.subs.find(([k]) => !SOLO.has(k))?.[0];
    const btn = c.strip.querySelector(`[data-key="${key?.key}"]`);
    if (key && btn) btn.after(...key.subs.filter(([k]) => SOLO.has(k)).map(([k, lab]) => h("button", { type: "button", class: "tab solo", "aria-pressed": String(k === sub), dataset: { sub: k }, text: lab,
      title: (k === "seq" ? rollTabTip(i) + " " : "") + (k === sub ? `Press again: the ${key.label} pages.` : ""), onclick: () => setPartTab(i, key.key, k === sub ? back : k) })));
  }
}
// the SEQ tab's tooltip (the list's note 62): when the pattern plays nothing, or plays as the arp's offsets
function rollTabTip(p) {
  const u = app.unit, q = u?.parts[p]?.p; if (!q) return "";
  const off = (mid) => { const m = u.menu?.find((x) => x.id === mid); return !!m && m.names?.[m.value - m.min] === "OFF"; };
  const t = [];
  if (off(29)) t.push("SEQ is OFF in SETTINGS > MODULES: the unit plays none of these steps (editing still works).");
  if (q[ID.P_AMODE] === 15) t.push(off(28) ? "ARP MODE is SEQ but ARP is OFF in SETTINGS > MODULES: the pattern plays nothing now." : "ARP MODE is SEQ: the steps are offsets for the keys you hold (C4 = no offset), timed by the arp's RATE and GATE.");
  return t.join("\n");
}
document.addEventListener("keydown", (ev) => {
  const strip = ev.target.closest?.(".tabs"); if (!strip) return;
  const tabs = [...strip.querySelectorAll("[role=tab]")], i = tabs.indexOf(document.activeElement);
  if (i < 0) return;
  const j = ev.key === "ArrowRight" ? (i + 1) % tabs.length : ev.key === "ArrowLeft" ? (i + tabs.length - 1) % tabs.length : ev.key === "Home" ? 0 : ev.key === "End" ? tabs.length - 1 : -1;
  if (j >= 0) { ev.preventDefault(); tabs[j].click(); strip.querySelectorAll("[role=tab]")[j].focus(); }
});
// key: a key (SOURCES .. COMMON: its tab shown last), or one of its tabs (osc1, lfo2, seq ...); sub: the key's tab (the tab strip under the keys)
export function setPartTab(p, key, sub = null) {
  if (!app.cols[p]) return;
  if (key == null && (sub === "sound" || sub === "more" || sub === "matrix")) { key = sub; sub = null; }   // (setPartTab(p, null, 'sound'): the tab itself)
  key = OLD_KEYS[key] ?? key;                           // (2026-11-23: the old tab keys open the tab that holds their pages now)
  if (!sub && key !== "sound" && key !== "more" && key !== "matrix" && !FORCE_KEYS.some((k) => k.key === key)) { sub = key; key = keyOfSub(key); }
  if (key == null && sub) key = keyOfSub(OLD_KEYS[sub] ?? sub), sub = OLD_KEYS[sub] ?? sub;   // (setPartTab(p, null, tab): that tab, also where a key has a tab of its own name: FILTERS, DIRT, COMMON)
  if (ONE_PAGE && key) { key = key === "matrix" || sub === "matrix" ? "matrix" : key === "more" || MORE_SUBS.includes(sub) ? "more" : "sound"; sub = null; }
  if (!key) return;
  if (sub) (app.sub[p] ??= {})[key] = sub;
  app.tabs[p] = key; app.target = p;
  if (ONE_PAGE && app.view !== "parts") setView("parts");   // (a sound tab brings the patch's page back under the header)
  renderStrip(p); fill(p);
  refreshAll();
}
export function setGlobalTab(key, showView = false) {
  app.gtab = key === "patterns" ? "patches" : key;   // (PATTERNS: a column of the PATCHES tab, owner 2026-11-24)
  if (showView) setView("global");
  renderStrip(2); fill(2); if (ONE_PAGE) renderStrip(0);
  refreshAll();
}
app.setPartTab = setPartTab; app.setGlobalTab = setGlobalTab;

function signature(p) { return isSeq(p) ? "roll" : ""; }
function fill(i) {
  const c = app.cols[i]; if (!c) return;
  if (i < 2 && !tabsOf(i).some((t) => t.key === app.tabs[i])) { app.tabs[i] = tabsOf(i)[0].key; renderStrip(i); }   // (a tab the unit does not offer)
  app.cells = app.cells.filter((x) => x.partBody !== i);
  for (const f of [...app.refreshers]) if (f.col === i) app.refreshers.delete(f);   // (the refreshers of the tab being replaced)
  const before = app.cells.length, prev = building;
  building = i;
  if (i === 2) { const wrap = h("div", { class: "gbody" }); buildGlobalTab(wrap); c.body.replaceChildren(wrap); }
  else {
    if (!isSeq(i) && app.rollViews[i]) { app.rollViews[i].destroy(); app.refreshers.delete(app.rollViews[i].refresh); app.rollViews[i] = null; }
    c.body.replaceChildren(buildPartTab(i, app.tabs[i])); app.sig[i] = signature(i);
    if (isSeq(i)) app.rollViews[i]?.attach();
  }
  building = prev;
  app.cells.slice(before).forEach((x) => { x.partBody = i; });
  c.body.scrollTop = 0;
  c.body.dataset.tab = tabKey(i);
  const t = tabsOf(i).find((x) => x.key === tabKey(i)); document.title = `L/RRY editor: ${i === 2 ? "UNIT " :  ""}${TAB[t?.key] ?? t?.label ?? ""}${i < 2 ? " " + (FORCE_KEYS.find((k) => k.key === app.tabs[i])?.subs.find(([k]) => k === subOf(i))?.[1] ?? "") : ""}`.trim();
}

function renderMain() {
  closeOverlay(true); dropRollViews(); app.stores = [];
  const main = clear($("main"));
  app.cells = []; app.cols = []; app.refreshers.clear(); app.sig = [];
  main.classList.toggle("empty", !app.unit);
  if (!app.unit) { applyTheme(null); return; }   // (T0229: before connecting the page is empty; the Connect button and the status line say the rest)
  const c0 = buildColumn(0), cg = buildGlobalColumn();   // (L/RRY: INFO NPART 1, one part)
  main.dataset.view = app.view; main.classList.add("onepart");
  main.append(c0, cg);
  for (let i = 0; i < 3; i++) { renderStrip(i); fill(i); }
  applyTheme(app.pal);
  refreshAll();
}
function setView(v) { app.view = v; $("main").dataset.view = v; fitSoon(); }
app.setView = setView;
function refreshAll() {
  const u = app.unit; if (!u) return;
  for (let p = 0; p < 1 && app.cols[p]; p++) {
    const c = app.cols[p];
    if (c.stripSig !== tabsOf(p).map((t) => t.key).join()) renderStrip(p);
    if (app.sig[p] !== signature(p)) fill(p);
    c.sel.classList.toggle("on", u.selected === p);
    { const k = u.parts[p].slot; if (!c.numEditing) c.num.textContent = k != null ? `#${k + 1}` : "#--"; c.snd.textContent = soundName(p); c.num.classList.toggle("none", k == null); }
    c.snd.title = u.parts[p].fromUnit && u.parts[p].slot == null ? "Recalled on the unit: the unit does not tell the editor which slot it plays." : "";
    {   // CATEGORY: the slot's, when the editor knows the slot (it loaded or stored it); the protocol does not say which slot a recall on the unit played
      const k = u.parts[p].slot, s = k != null ? u.slots?.[k] : null;
      c.cat.textContent = s && s.cat != null ? `CATEGORY ${CATEGORY_NAMES[s.cat] ?? "-"}` : "";
      c.cat.title = s ? `The category of slot #${k + 1} (set when saving, on the PATCHES tab).` : "";
    }
    const rt = c.body.querySelector('[data-sub="seq"]'); if (rt) rt.title = rollTabTip(p);
  }
  if (activePart() !== app._act) { app._act = activePart(); applyTheme(app.pal); }
  for (const c of app.cells) c.refresh();
  for (const f of app.refreshers) f();
  const w = u.writable;
  $("main").classList.toggle("readonly", !w);
  if (!w) say(u.compat, "warn");
  fitSoon();
}
let raf = 0;
app.refresh = () => { if (!raf) raf = requestAnimationFrame(() => { raf = 0; refreshAll(); }); };

// ---- the fit (T0229, owner: no scroll bars, sideways or down). Below the smallest room, 1260 x 600 inside the browser, the whole page is drawn smaller (CSS zoom)
// instead of scrolling. As a last safety a column whose tab is a few pixels too tall shrinks itself, down to 85 % at most (owner, sizing policy: Full HD 1920 x 1080 is the target and must fit; a smaller window scales; a tab that still does not fit at 85 % scrolls, the last resort) (the overflow test in test_layout.mjs
// checks every tab at its natural size, without this safety: a tab that needs it fails the build)
const MIN_W = 1260, MIN_H = 600;
function fitPage() {
  const W = document.documentElement.clientWidth || innerWidth, H = innerHeight, z = Math.min(1, W / MIN_W, H / MIN_H), b = document.body.style;
  if (z < 1) { b.zoom = String(z); b.width = `${W / z}px`; b.height = `${H / z}px`; } else { b.zoom = ""; b.width = ""; b.height = ""; }
  app.zoom = z;
  // the logo (owner, sizing policy): 84 px on a Full HD window (940 px of browser room), in proportion to the window height below that, never under 56 px as drawn on the screen (the page zoom is divided out)
  const logo = Math.max(56, Math.min(84, 84 * H / 940));
  document.documentElement.style.setProperty("--logo", `${logo / z}px`);
  app.logoPx = logo;
}
function fitColumns() {
  const off = document.documentElement.classList.contains("nofit");
  for (const c of app.cols) {
    // (the SETTINGS column's wrapper too, owner 2026-11-24: no scroll bar at 1512 x 860; PATCHES fills the column and its lists scroll inside, as designed)
    const t = c?.body.firstElementChild, gb = t?.classList.contains("gbody") && !t.querySelector(":scope > .patches, :scope > .patwrap");
    if (!t || !(t.classList.contains("tabbody") || gb) || t.classList.contains("rolltab")) continue;
    t.style.zoom = "";
    if (off) continue;
    const cs = getComputedStyle(c.body), room = c.body.clientHeight - 2, need = t.scrollHeight + 2 * parseFloat(cs.paddingTop || 0);
    let z = need > room + 1 && room > 0 ? Math.max(0.85, room / need) : 1;
    // the SOUND page is drawn for Full HD (1863 px wide): a narrower window draws it smaller instead of scrolling sideways (owner 2026-11-24: a 1728 px Mac window scrolled)
    const gp = t.querySelector(":scope > .gpage");
    if (gp) {
      const wRoom = c.body.clientWidth - parseFloat(cs.paddingLeft || 0) - parseFloat(cs.paddingRight || 0) - 2, wNeed = gp.offsetWidth;
      if (wNeed > wRoom && wRoom > 0) z = Math.min(z, wRoom / wNeed);
      // (already drawn smaller for the width: a few percent more for the height rather than a scroll bar, owner 2026-11-24)
      if (z < 0.85 && need > room + 1 && room > 0) z = Math.min(z, Math.max(z * 0.94, room / need));
    }
    if (z < 1) t.style.zoom = String(z);
  }
}
let fitRaf = 0;
app.fitNow = () => { fitColumns(); };
function fitSoon() { if (!fitRaf) fitRaf = requestAnimationFrame(() => { fitRaf = 0; fitColumns(); }); }
addEventListener("resize", () => { fitPage(); fitSoon(); });
fitPage();

// ---- the active part and the header (1.1, owner items 47, 48): the part markers (the part number, the dim voices-left number), the battery, the octave view, the DEMO switch
const activePart = () => app.active ?? app.unit?.selected ?? 0;
function setActive(p) { if (app.active === p) return; app.active = p; applyTheme(app.pal); app.refresh(); }
app.setActive = setActive;
const VOICES_LEFT = [8];                           // the demo's voices-left numbers (the unit's polyphony budget: 8 to 10 notes per part); a real unit does not report them to the editor
// the third cell (item 153): the number of voices still free in POLY; M, L, U in MONO, LEGATO, UNISON (as the unit's capsule)
const voiceCell = (p) => ["", "M", "L", "U"][(app.unit?.parts[p]?.p[ID.P_VOICE] | 0) & 3] || String(VOICES_LEFT[p]);
function renderMarkers() {
  const m = $("markers"), b = $("batt"), u = app.unit; if (!m) return;
  if (!u) { m.replaceChildren(); b.hidden = true; $("octbtn").hidden = true; return; }
  const act = activePart();
  m.replaceChildren(...u.parts.map((_, p) => p).map((p) => h("button", { type: "button", class: "pm" + (p === act ? " act" : ""), dataset: { part: p }, title: `${PN(p)}: ${p === act ? "the active part" : "click to make it the active part"}${DEMO ? ". The dim cell: the voices still free in POLY (a demo value), M in MONO, L in LEGATO, U in UNISON." : ""}`,
    "aria-pressed": String(p === act), onclick: () => setActive(p) }, h("b", { class: "pn", text: String(p + 1) }), h("i", { class: "pv", text: DEMO ? voiceCell(p) : "" }))));
  b.hidden = !DEMO; $("octbtn").hidden = !DEMO;
}
function setOctave(v) { app.octave = Math.max(-3, Math.min(3, v)); drawOctave(); }
function drawOctave() {
  const o = app.octave ?? 0, t = o > 0 ? `+${o}` : String(o);
  $("octval").textContent = t;
  const v = $("octview"); if (!v) return;
  v.querySelector(".octnum").textContent = t;
  v.querySelectorAll(".octdots i").forEach((d, k) => d.classList.toggle("on", k - 3 === o));
}
// OCTAVE as a view of its own (approved page PAGES_V1_octave.png): the header and the footer stay; in the middle the octave number, large, and seven dots for -3 to +3
function toggleOctave(on) {
  let v = $("octview");
  if (on === false || (on == null && v)) { v?.remove(); $("octbtn").classList.remove("on"); return; }
  if (v) return;
  v = h("div", { id: "octview", class: "octview", role: "dialog", "aria-label": "OCTAVE" },
    h("div", { class: "octtitle", text: "OCTAVE" }),
    h("div", { class: "octmid" }, h("button", { type: "button", class: "octstep", text: "OCT -", onclick: () => setOctave((app.octave ?? 0) - 1), title: "Octave down (OCT -)" }), h("div", { class: "octnum" }),
      h("button", { type: "button", class: "octstep", text: "OCT +", onclick: () => setOctave((app.octave ?? 0) + 1), title: "Octave up (OCT +)" })),
    h("div", { class: "octdots" }, ...[0, 1, 2, 3, 4, 5, 6].map(() => h("i"))),
    h("button", { type: "button", class: "ghost small octclose", text: "Close", onclick: () => toggleOctave(false) }));
  $("main").append(v); $("octbtn").classList.add("on"); drawOctave();
}
app.toggleOctave = toggleOctave; app.setOctave = setOctave;
function leaveDemo() {
  const u = new URL(location.href);
  if (DEMO) { u.searchParams.delete("demo"); u.searchParams.delete("mock"); u.hash = window.__LRRY_DEMO_FILE ? "#nodemo" : ""; }
  else { u.searchParams.set("demo", "1"); u.hash = ""; }
  const same = u.pathname === location.pathname && u.search === location.search;
  location.href = u.toString(); if (same) location.reload();
}

// ---- the unit's colour (MENU > COLOR, id 0 = the palette index of the firmware's UI_PALETTES, layout.json)
function applyTheme(i) {
  const root = document.documentElement.style;
  const known = ["--bg", "--fg", "--dim", "--line", "--panel", "--acc", "--accfg", "--page", "--warn", "--ok"];
  const set = (el, vars) => { for (const k of known) el.setProperty(k, vars[k]); };
  const act = activePart(), cols = DEMO ? ["#FF6A1A"] : null, tv = (part) => look11Vars(i, part, act, cols);
  const unset = (el) => { for (const k of known) el.removeProperty(k); };
  if (i == null) { unset(root); root.removeProperty("color-scheme"); document.documentElement.dataset.scheme = matchMedia("(prefers-color-scheme: dark)").matches ? "dark" : "light"; $("unit").title = ""; return; }
  set(root, tv(2)); root.setProperty("color-scheme", isDark(i) ? "dark" : "light"); document.documentElement.dataset.scheme = isDark(i) ? "dark" : "light";
  for (let k = 0; k < 3; k++) if (app.cols[k]) set(app.cols[k].col.style, tv(k));
  const pc = cols ?? [L.PALETTES.LIST[i]?.c?.[0]];
  root.setProperty("--p1", pc[0] ?? "#FF6A1A");   // (ORANGE, the unit's default palette: tools/gen_ui_palettes.py)
  renderMarkers();
  $("unit").title = `The unit's colour: ${paletteName(i)}`;
}
function setPalette(i) {
  if (!Number.isInteger(i) || i === app.pal) return;
  app.pal = i; applyTheme(i);
}
let themeTimer = 0;
let pointerHeld = false;                                // a pointer button is down in the editor (a slider drag): the unit's poll does not write over controls meanwhile
document.addEventListener("pointerdown", () => { pointerHeld = true; }, true);
for (const ev of ["pointerup", "pointercancel", "blur"]) addEventListener(ev, () => { pointerHeld = false; }, true);
async function pollTheme() {
  const u = app.unit; if (!u || u.info.menuCount == null || document.hidden) return;
  try { const m = parseMenu(await u.req(CMD.MENU_DESC, [0], 1500)); if (m && m.id === 0) setPalette(m.value); } catch { /* the next poll */ }
}
function startTheme(u) {
  stopTheme(); app.pal = null;
  if (u.info.menuCount == null) { setPalette(L.PALETTES.DEFAULT); return; }   // firmware that does not describe its MENU: the default theme
  pollTheme().then(() => { if (app.pal == null) setPalette(L.PALETTES.DEFAULT); });
  themeTimer = setInterval(pollTheme, 2000);
}
function stopTheme() { clearInterval(themeTimer); themeTimer = 0; app.pal = null; }
matchMedia("(prefers-color-scheme: dark)").addEventListener?.("change", () => { if (app.pal == null) applyTheme(null); });

// ---- events from the unit
function wire(u) {
  u.isBusy = () => pointerHeld;                         // (0.2.25: the poll leaves the settings alone while a control is being dragged)
  u.on("menu", (items) => { const c = items?.find((m) => m.id === 0); if (c) setPalette(c.value); app.refresh(); })
    .on("bypass", () => app.refresh()).on("morph", () => app.refresh()).on("param", () => app.refresh()).on("global", () => app.refresh()).on("reload", () => { app.refresh(); }).on("selected", () => app.refresh())
    .on("error", (e) => app.fail(e)).on("patches", () => { app.refresh(); app.patchesChanged?.(); }).on("step", (d) => { app.stores[d.part]?.external(d.index); app.stepChanged?.(d); });
  u.on("reload", (d) => { for (const st of app.stores) if (st && (d.part < 0 || d.part === st.part)) st.invalidate(); });
}

// ---- connect
function setStatus(text, cls = "") { const e = $("unit"); e.textContent = text; e.className = "unit " + cls; }
let connecting = false, auto = false;   // auto: connect by itself when the unit appears (MIDI already allowed; off after the user's Disconnect)
async function connect() {
  if (connecting || app.unit) return;
  connecting = true; auto = true;
  $("connect").disabled = true; setStatus("Looking for the FM-1 ..");
  try {
    let link;
    if (MOCK) {
      const { MockUnit, MockLink } = await import("./mockunit.js");
      app.mock = new MockUnit({ pat32: MOCK === "pat32", caps: MOCK === "old" ? 3 : 31, morphFader: MOCK !== "old", playing: MOCK === "playing", patchRaw: MOCK !== "old", version: MOCK === "old" ? "L/RRY 0.2.13 bet" : DEMO ? "L/RRY 0.1.0-test2" : undefined });   // (the DEMO and ?mock=1: the L/RRY unit, one part)
      link = new MockLink(app.mock, 2);
      if (DEMO) seedDemo(app.mock);
    } else {
      let midi;
      try { midi = await navigator.requestMIDIAccess({ sysex: true }); } catch { setStatus("MIDI access with SysEx was refused. Allow it and press Connect again.", "warn"); return; }
      const named = (p) => /l\/?rry|larry/i.test(p.name || "") && p.state !== "disconnected";
      const input = [...midi.inputs.values()].find(named), output = [...midi.outputs.values()].find(named);
      if (app.midi !== midi) {   // (the unit may come later: watched from here on)
        app.midi = midi;
        midi.onstatechange = (e) => { if (e.port.state === "disconnected" && app.ports?.includes(e.port) && app.unit) lost("The FM-1 was disconnected."); };
        watchUnit(midi, { wanted: () => auto && !app.unit && !connecting, go: connect });
      }
      if (!input || !output) { setStatus("No FM-1 found. Connect it by USB, close other programs that use it (the installer, another editor) and press Connect again.", "warn"); return; }
      link = new Link(input, output);
      app.ports = [input, output];
    }
    const u = new Unit(link); wire(u);
    await u.connect();
    if (DEMO) {   // the demo's sound: a patch in the part (slot number as in the approved pictures: #5), the 1.1 values on the new knobs, PART 1 selected
      await u.listSlots();
      for (const [p, slot] of [[0, 4]]) { await u.loadSlot(p, slot); u.parts[p].name = u.slots?.[slot]?.name ?? null; }
      seedDemo(app.mock); app.mock.selected = 0;
      for (let k = 0; k < u.nparts; k++) await u.readPart(k); await u.select(0);
      app.octave = 0; app.active = 0;
    }
    app.unit = u;
    setStatus(DEMO ? "DEMO: a simulated L/RRY, no unit connected" : `Connected: ${u.info.version}${MOCK ? " (simulated)" : ""}`, "good");
    $("connect").hidden = true; $("disconnect").hidden = DEMO;
    startTheme(u);
    renderMain();
    if (u.info.menuCount != null && !u.menu) u.readMenu().then(() => app.refresh()).catch(() => {});
    if (u.compat) say(u.compat, "warn");
    else say("");
  } catch (e) {
    setStatus(`The unit did not answer (${e.message}). Check the USB cable and that no other page uses the FM-1.`, "warn");
    app.unit?.disconnect?.(); app.unit = null; $("connect").hidden = false; $("disconnect").hidden = true;
  } finally { connecting = false; $("connect").disabled = false; }
}
function lost(why) {
  stopTheme(); app.unit?.disconnect?.(); app.unit = null; setStatus(why, "warn"); $("connect").hidden = false; $("disconnect").hidden = true; renderMain();
}
guardPage(say);
$("connect").addEventListener("click", connect);
$("disconnect").addEventListener("click", () => { auto = false; lost("Disconnected."); });
$("demosw").setAttribute("aria-pressed", String(DEMO)); $("demosw").addEventListener("click", leaveDemo);
$("demoleave").addEventListener("click", leaveDemo); $("demobar").hidden = !DEMO; document.body.classList.toggle("demo", DEMO);
$("octbtn").addEventListener("click", () => toggleOctave());
document.addEventListener("keydown", (ev) => { if (ev.key === "Escape" && $("octview")) toggleOctave(false); });

if (MOCK) {
  $("mockbar").hidden = false;
  $("mockturn").addEventListener("click", () => {
    const m = app.mock; if (!m) return;
    const part = m.selected, id = 45 + 0, d = L.TP[id], v = Math.max(d.min, Math.min(d.max, m.parts[part].p[id] > 40 ? 20 : 70));
    m.deviceTurn(part, id, v);
    say(`Simulated knob turn on the unit: ${PN(part)} CUT = ${v}.`);
  });
  $("mockcolor").addEventListener("click", () => { const m = app.mock; if (!m) return; const n = L.PALETTES.LIST.length, i = ((app.pal ?? 0) + 1) % n; m.devicePalette(i); say(`Simulated MENU > COLOR on the unit: ${paletteName(i)} (the page follows within 2 s).`); });
} else if (!navigator.requestMIDIAccess) { setStatus("This browser cannot talk to the FM-1. Open this page in Chrome or Edge on a computer.", "warn"); $("connect").disabled = true; }
if (!MOCK && navigator.requestMIDIAccess) sysexGranted().then((ok) => { if (ok) connect(); else setStatus(HINT); });   // MIDI already allowed: connect by itself
if ($("backuplink")) $("backuplink").href = "./backup.html" + location.search;
setView("parts"); renderMain();
if (MOCK) connect();
export { app, edit };
