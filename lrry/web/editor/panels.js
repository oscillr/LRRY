// SPDX-License-Identifier: GPL-3.0-only
// L/RRY editor: the tabs that are not a grid of parameters: PATCHES, PATTERNS, SETTINGS (MENU), MIDI (routing and learn map), the SEQ steps.
import { h, clear, ask, askText } from "./ui_util.js";
import { L, ID, descOf, CATEGORIES, partWord, isMatrixId } from "./layout.js";
import { dropZone, hasFiles, filesOf, readBytes, saveText } from "./dropzone.js";
import * as S from "./stored.js";
import { MENU_LONG, longDesc } from "./labels.js";

const pad = (n, w = 2) => String(n).padStart(w, "0");
const partSel = (app, label = "Part") => {
  const s = h("select", { "aria-label": label }, h("option", { value: 0, text: partWord() }));   // (L/RRY has one part)
  s.value = app.target; s.addEventListener("change", () => { app.target = +s.value; });
  return s;
};

// ---------------------------------------------------------------- PATCHES (the patch librarian: patches_ui.js)
export { buildPatches } from "./patches_ui.js";

// ---------------------------------------------------------------- PATTERNS (0.2.25: the pattern slots P01.., stored.js; editor2: ONE list for the whole device, none empty, nothing protected)
// Recall / Save to unit act on the pattern now playing (L/RRY plays one patch: no part named, owner 2026-11-24).
export function buildPatterns(app, wrap) {
  const u = app.unit, box = h("div", { class: "patlist pats", role: "list" });
  const fileIn = h("input", { type: "file", accept: ".json,application/json", hidden: true, "aria-label": "Pattern file", onchange: async (e) => { const f = e.target.files[0]; e.target.value = ""; if (f) await importFile(f); } });
  wrap.append(h("div", { class: "patwrap" },
    h("div", { class: "row" },
      h("button", { class: "ghost small", text: "Load from unit", title: "Reads the pattern slots from the unit (stops playback on the unit)", onclick: load }),
      h("button", { class: "ghost small", text: "Download all", title: "One file on this computer with every pattern slot", onclick: () => download(null) }),
      h("button", { class: "ghost small", text: "Import file...", onclick: () => fileIn.click() }), fileIn),
    box));
  let slots = null, objs = null;
  const part = () => app.target ?? 0;
  async function load() { try { app.say("Reading the pattern slots ..."); const r = await S.readPatterns(u); slots = r.slots; objs = r.objs; draw(); if (slots.length) app.say("Pattern slots read.", "good"); else app.say("This unit does not report its 32 pattern slots (its firmware is older than this editor).", "warn"); } catch (e) { app.fail(e); } }
  function draw() {
    clear(box);
    if (!slots) return;
    for (let s = 0; s < slots.length; s++) {
      const it = slots[s];
      box.append(h("div", { class: "mrow2", role: "listitem", title: it ? `${S.P_LABEL(s)} ${it.name}: ${it.len} steps` : S.P_LABEL(s) }, h("b", { text: S.P_LABEL(s) }), h("span", { class: "n", text: it ? it.name || "(no name)" : "" }),
        h("span", { class: "acts" },
          h("button", { class: "ghost small", text: "Recall", disabled: !it, title: `Its steps and settings replace the pattern now playing (the sound stays)`, onclick: () => recall(s, part()) }),
          h("button", { class: "ghost small", text: it ? `Replace ${S.P_LABEL(s)} ${it.name}`.trim() : "Save to unit", title: `Save the pattern now playing into this slot of the unit`, onclick: () => store(s, part()) }),
          h("button", { class: "ghost small", text: "Download file", disabled: !it, onclick: () => download(s) }),
          h("button", { class: "ghost small", text: "Rename...", disabled: !it, onclick: () => rename(s) }))));
    }
  }
  const rec = (s) => S.patternRecord(objs, s);
  async function recall(s, p) {
    if (!(await ask(`Recall ${S.P_LABEL(s)}`, [`"${slots[s].name || S.P_LABEL(s)}" replaces the pattern now playing (64 steps, LENGTH, DIVISION, SWING, GATE, QUANTIZE). The sound stays. Nothing is saved until you save the patch.`], "Recall"))) return;
    await app.run(`Recalling ${S.P_LABEL(s)}`, () => S.recallPattern(u, p, rec(s), (i, n) => app.say(`Recalling ${S.P_LABEL(s)}: step ${i} of ${n} ...`)));
    app.stores?.[p]?.invalidate(); app.refresh();
  }
  async function store(s, p) {
    const nn = await askText(`Save the pattern to ${S.P_LABEL(s)}`, [...(slots?.[s] ? [`${S.P_LABEL(s)} holds "${slots[s].name}". It will be OVERWRITTEN.`] : []), "The unit stops playback while it writes."], slots?.[s]?.name || `PATTERN ${s + 1}`, "Save");
    if (!nn) return;
    await app.run(`Saving ${S.P_LABEL(s)}`, async () => { const r = await S.patternOfPart(u, p, nn); await S.storePattern(u, s, r); });
    await load();
  }
  async function rename(s) {
    const nn = await askText(`Rename ${S.P_LABEL(s)}`, ["Only the name changes. The unit stops playback while it writes."], slots[s].name, "Rename");
    if (!nn) return;
    await app.run("Renaming", async () => { const d = S.decodePattern(rec(s)); d.name = nn; await S.storePattern(u, s, S.encodePattern(d)); });
    await load();
  }
  async function download(slot) {
    if (!slots) await load(); if (!slots) return;
    const list = (slot == null ? [...Array(slots.length).keys()] : [slot]).filter((s) => rec(s)).map((s) => ({ slot: s, bytes: rec(s) }));
    if (!list.length) { app.say("No pattern slot holds a pattern.", "warn"); return; }
    const name = slot == null ? `lrry-patterns-${list.length}.lrry-patterns.json` : `lrry-pattern-${S.P_LABEL(slot)}.lrry-patterns.json`;
    saveText(app, name, JSON.stringify(S.patternFile(list, u.info.version), null, 1) + "\n");
    app.say(`Downloaded ${name} to this computer.`, "good");
  }
  async function importFile(f) {
    const r = S.parsePatternFile(new TextDecoder().decode(await readBytes(f)));
    if (!r.ok) { app.say(`${f.name}: ${r.error}`, "warn"); return; }
    const ok = r.patterns.filter((x) => x.bytes);
    if (!ok.length) { app.say(`${f.name}: no readable pattern in it.`, "warn"); return; }
    if (!slots) await load();
    const pick = await new Promise((resolve) => {
      const dlg = h("dialog", { class: "ask", "aria-label": "Import a pattern" });
      const which = h("select", { "aria-label": "Pattern from the file" }, ok.map((m, i) => h("option", { value: i, text: `${m.slot != null ? S.P_LABEL(m.slot) + "  " : ""}${m.name}` })));
      const to = h("select", { "aria-label": "Where" }, h("option", { value: "p0", text: `into ${partWord()} (its pattern now, not stored)` }),
        Array.from({ length: slots?.length ?? 0 }, (_, s) => h("option", { value: `s${s}`, text: `into the unit's slot ${S.P_LABEL(s)}  ${slots?.[s] ? `(replaces "${slots[s].name}")` : ""}`.trim() })));
      const done = (v) => { dlg.close(); dlg.remove(); resolve(v); };
      dlg.append(h("h2", { text: "Import a pattern" }), h("p", { text: `From the file ${f.name}.` }), h("label", { class: "row" }, h("span", { text: "Pattern" }), which), h("label", { class: "row" }, h("span", { text: "Where to" }), to),
        h("div", { class: "row end" }, h("button", { class: "ghost", text: "Cancel", onclick: () => done(null) }), h("button", { text: "Import", onclick: () => done({ m: ok[+which.value], to: to.value }) })));
      dlg.addEventListener("cancel", (e) => { e.preventDefault(); done(null); }); document.body.append(dlg); dlg.showModal();
    });
    if (!pick) return;
    if (pick.to[0] === "p") { const p = +pick.to[1]; await app.run(`Recalling "${pick.m.name}" into PART ${p + 1}`, () => S.recallPattern(u, p, pick.m.bytes)); app.stores?.[p]?.invalidate(); app.refresh(); }
    else { const s = +pick.to.slice(1); await app.run(`Writing "${pick.m.name}" into ${S.P_LABEL(s)}`, () => S.storePattern(u, s, pick.m.bytes)); await load(); }
  }
  draw(); load();
}

// ---------------------------------------------------------------- SETTINGS (MENU)
export function buildSettings(app, wrap) {
  const u = app.unit, box = h("div", { class: "menu tabbody" });
  wrap.append(box);
  if (u.info.menuCount == null) { box.append(h("p", { class: "warn", text: "This firmware does not describe its SETTINGS to an editor." })); return; }
  async function load() {
    box.replaceChildren(h("p", { class: "small", text: "Reading the settings ..." }));
    try { draw(await u.readMenu()); } catch (e) { app.fail(e); }
  }
  function draw(items) {
    clear(box);
    const tabs = new Map();
    for (const m of items) { if (m.id >= 33 && m.id <= 43 || m.id === 32 || m.id === 64) continue;   // (32 PERF LEAVE: not on the L/RRY unit's pages; 64 the chorus's HISS: the CHORUS box's)
        // BASS MONO (0.2.19, id 33), COMP (0.2.21, ids 34..37), WIDTH (0.2.23, id 42; id 43, DRIVE, is gone) are the GLOBAL tab's MASTER cards, not settings; ids 38..41 (the removed sidechain's MIDI setup) are unused
      if (!tabs.has(m.tab)) tabs.set(m.tab, { name: m.tabName, items: [] }); tabs.get(m.tab).items.push(m); }
    for (const [, t] of [...tabs].sort((a, b) => a[0] - b[0])) {
      const card = h("section", { class: "card" }, h("h3", {}, h("span", { class: "ttl", text: t.name || "SETTINGS", title: "The unit's own SETTINGS (names, ranges and sections come from the unit). A change is applied at once; the unit writes it to its memory when playback is stopped." })));
      const g = h("div", { class: "grid" });
      for (const m of t.items) g.append(menuControl(m));
      card.append(g); box.append(card);
    }
  }
  function menuControl(m) {
    const val = h("span", { class: "val" }), unit = h("span", { class: "unit" });
    const show = () => { val.textContent = m.kind === 0 ? m.names[m.value - m.min] ?? m.value : m.kind === 2 ? (m.value / 10).toFixed(1) : String(m.value); unit.textContent = m.kind !== 0 ? m.unit : ""; };   // kind 2 (0.2.22): tenths of the unit, one decimal
    const apply = async (v) => {
      if (m.id === 11 && !(await ask("USB SERIAL", ["Changing USB SERIAL makes the unit disconnect from USB and come back (USB-MIDI and USB audio go away for about a second). This page loses the connection: press Connect again afterwards."], "Change", true))) { input.value = m.value; return; }
      try { m.value = await u.setMenu(m.id, v); show(); if (m.id === 11) app.say("The unit re-enumerates: press Connect again in a moment.", "warn"); } catch (e) { app.fail(e); input.value = m.value; }
    };
    const input = m.kind === 0
      ? h("select", { "aria-label": m.name, onchange: (e) => apply(+e.target.value) }, m.names.map((n, i) => h("option", { value: m.min + i, text: n })))
      : h("input", { type: "range", min: m.min, max: m.max, step: 1, "aria-label": m.name, oninput: (e) => { m.value = +e.target.value; show(); }, onchange: (e) => apply(+e.target.value) });
    input.value = m.value; show();
    return h("div", { class: "cell", title: m.name !== (MENU_LONG[m.name] ?? m.name) ? `On the unit: ${m.name}` : "" }, h("div", { class: "top" }, h("span", { class: "lab", text: MENU_LONG[m.name] ?? m.name }), h("span", { class: "right", hidden: m.kind === 0 }, val, unit)), input);
  }
  load();
}

// ---------------------------------------------------------------- MIDI
export function buildMidi(app, wrap, globalCell, card) {
  const u = app.unit;
  const shown = (id, label, p) => longDesc(descOf(p, id), id)?.label ?? label;   // (T0229: the editor's names, never the unit's short codes)
  wrap.append(h("div", { class: "tabbody" }, card("MIDI", [globalCell(ID.G_ROUTE)], { tip: "OWN CHANNEL: only the CHANNEL set on the unit (SETTINGS > MIDI) plays the sound. ANY CHANNEL: every channel plays the sound." })));
}

// ---------------------------------------------------------------- MIDI MAP (1.1, owner item 15): the CC assignments (the unit's MIDI learn map, up to 16) shown and changed on the computer.
// One row per assignment: CC number (click, type, Enter), PART, DESTINATION (a drop-down with the box as heading and the destination's name under it, as in the matrix). The unit has no MIDI MAP page.
const BOX_OF = { "AMP ENV": [1, 2, 3, 4, 6, 7, 102], "FILTER ENV": [73, 74, 75, 76, 114], "LFO 1": [10, 9, 91, 12, 92, 11, 93, 13, 14, 15, 16], "LFO 2": [78, 77, 83, 80, 84, 79, 85],
  "MULTI FILTER": [45, 46, 47, 48, 27], "TWIN FILTER": [43, 25, 26, 101, 106], "EFFECTS": [34, 35, 36], MIXER: [0, 39] };
const DEST_LABEL = { 6: "PITCH", 7: "TIMBRE", 102: "ENV SYNC", 114: "MULTI CUTOFF", 13: "PITCH", 14: "MULTI CUTOFF", 15: "TIMBRE", 16: "AMP" };
const TITLE_BOX = { "VOICE 1/2": "VOICE", "VOICE 2/2": "VOICE",
  "ARP 1/3": "ARPEGGIATOR", "ARP 2/3": "ARPEGGIATOR", "ARP 3/3": "ARPEGGIATOR", CHORD: "CHORD", "MULTI FILTER 1/2": "MULTI FILTER", "MULTI FILTER 2/2": "MULTI FILTER", "AMP DEST": "AMP ENV", "ENV 2": "FILTER ENV", "ENV 2 DEST": "FILTER ENV" };
export function buildMidiMap(app, wrap, card) {
  const u = app.unit;
  const boxOf = new Map(); for (const [b, ids] of Object.entries(BOX_OF)) ids.forEach((id) => boxOf.set(id, b));
  const pageOf = new Map(); for (const pg of L.PAGES) pg.ids.forEach((id) => { if (id >= 0 && !pageOf.has(id) && pg.scope === "TRACK") pageOf.set(id, TITLE_BOX[pg.title] ?? pg.title); });
  const destOf = (p, id) => {   // { box, name } of a parameter of part p
    const d = descOf(p, id), box = boxOf.get(id) ?? pageOf.get(id) ?? "PART";
    return { box, name: DEST_LABEL[id] ?? (d ? (longDesc(d, id)?.label ?? d.label) : String(id)) };
  };
  const options = (p) => {
    const groups = new Map();
    for (let id = 0; id < L.P_COUNT; id++) {
      const d = descOf(p, id); if (!d || d.label[0] === "-" || d.max <= d.min || !(pageOf.has(id) || boxOf.has(id))) continue;
      if (isMatrixId(id)) continue;   // (owner 2026-12-01: the 12 slots' ids, layout.js MSLOT_IDS)
      if (id === ID.P_LEVEL) continue;   // (owner 2026-11-23: no MIXER LEVEL on L/RRY; the unit refuses it as a target)   // (the matrix's own rows are not MIDI destinations of their own)
      const { box, name } = destOf(p, id);
      if (!groups.has(box)) groups.set(box, []);
      groups.get(box).push([id, name.startsWith(box) ? name : `${box} ${name}`]);   // (the full name: the box, then the destination, as item 55 asks where no category is shown)
    }
    return groups;
  };
  const fillSelect = (sel, p, value) => {
    clear(sel);
    for (const [box, items] of options(p)) sel.append(h("optgroup", { label: box }, items.map(([id, name]) => h("option", { value: id, text: name }))));
    if (value != null) sel.value = value;
  };
  const note = h("p", { class: "warn small" }), count = h("span", { class: "small" }), rows = h("div", { class: "mmrows" });
  const cc = h("input", { type: "number", min: 0, max: 127, value: 74, "aria-label": "CC number" }), part = h("select", { "aria-label": "Part" }, h("option", { value: 0, text: partWord() }));
  const pid = h("select", { "aria-label": "Destination" });
  part.addEventListener("change", () => fillSelect(pid, u.parts[+part.value])); fillSelect(pid, u.parts[0]);
  const head = h("div", { class: "mmrow mmhead", "aria-hidden": "true" }, h("span", { text: "CC" }), h("span", { text: "" }), h("span", { text: "DESTINATION" }), h("span"));
  const box = card("MIDI MAP", [], { reset: false, tip: "A CC that arrives on any channel MIDI IN lets through sets one parameter of one part over its whole range. Up to 16 assignments; the unit keeps the map in its settings. The unit does not say when it learns a CC itself: press Reload." });
  box.grid.replaceWith(h("div", { class: "mmwrap" }, note, head, rows, h("div", { class: "mmrow mmadd" }, cc, part, pid, h("button", { class: "small", text: "Assign", onclick: assign })),
    h("div", { class: "row" }, count, h("span", { class: "grow" }), h("button", { class: "ghost small", text: "Reload", onclick: load }), h("button", { class: "ghost small danger", text: "Clear all...", onclick: clearAll }))));
  box.classList.add("mmcard");
  wrap.append(h("div", { class: "tabbody" }, box));
  async function load() { try { draw(await u.readLearn()); } catch (e) { app.fail(e); } }
  function draw(map) {
    clear(rows);
    if (map == null) { note.textContent = "This firmware has no MIDI learn map."; count.textContent = ""; return; }
    note.textContent = ""; count.textContent = `${map.length} of 16 assignments`;
    for (const e of map) {
      const pi = Math.min(e.track, u.nparts - 1), ccIn = h("input", { type: "number", min: 0, max: 127, value: e.cc, "aria-label": "CC number" });
      const ps = h("select", { "aria-label": "Part" }, h("option", { value: 0, text: partWord() })); ps.value = pi;
      const ds = h("select", { "aria-label": "Destination" }); fillSelect(ds, u.parts[pi], e.id);
      const change = async () => { await app.run("Changing", async () => { if (+ccIn.value !== e.cc) await u.learnClear(e.cc); await u.learnSet(+ccIn.value, +ps.value, +ds.value); }); draw(u.learn); };
      ccIn.addEventListener("change", change); ds.addEventListener("change", change);
      ps.addEventListener("change", async () => { fillSelect(ds, u.parts[+ps.value], ds.value); await change(); });
      rows.append(h("div", { class: "mmrow" }, ccIn, ps, ds, h("button", { class: "ghost small", text: "Clear", onclick: async () => { await app.run("Clearing", () => u.learnClear(e.cc)); draw(u.learn); } })));
    }
    if (!map.length) rows.append(h("p", { class: "small", text: "No assignment yet. Pick a CC, a part and a destination, then press Assign." }));
  }
  async function assign() { await app.run("Assigning", () => u.learnSet(+cc.value, +part.value, +pid.value)); draw(u.learn); }
  async function clearAll() { if (await ask("Clear MIDI map", ["Every assignment is cleared (the unit saves the empty map)."], "Clear all", true)) { await app.run("Clearing", () => u.learnClear(null)); draw(u.learn); } }
  load();
}

