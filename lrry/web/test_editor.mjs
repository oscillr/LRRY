// SPDX-License-Identifier: GPL-3.0-only
// The sound editor (web/editor/): layout from the firmware tables, descriptors that follow the sound, the honesty rule, and every unit operation
// against the simulated unit (editor/mockunit.js): live GET / SET with WATCH both ways, patches, MENU, MIDI learn, steps, refusals.
//   node web/test_editor.mjs      (use the emsdk node: the Homebrew one is broken here)
import { L, ID, P_E0, descOf, valueText, inertReason, voiceWhy, isEnum, gdescOf, ginert, shimShown, dmdAfterMode, dstWhy, dstName, uncoveredPages, PART_TABS, GLOBAL_TABS, pageByTitle, matrixSlots, pageControls, enumOrder, matrixSecondShown, isBipolar, bipolarZero } from "./editor/layout.js";
import { readFile } from "node:fs/promises";
import { MockUnit, MockLink, defaultPart, unitBrowse } from "./editor/mockunit.js";
import { Unit, UnitError } from "./editor/unit.js";
import { parseInfo } from "./editor/proto.js";
import { loadItemIntoPart as loadItemIntoPartT } from "./editor/librarian.js";
import { themeVars, palette, isDark, lum, mix } from "./editor/theme.js";
import { sysexGranted, watchUnit, findUnit, HINT } from "./editor/autoconnect.js";

let fails = 0;
const ok = (c, what) => { console.log(`${what.padEnd(104)} ${c ? "ok" : "FAIL"}`); if (!c) fails++; };
const rejects = async (f, re) => { try { await f(); return false; } catch (e) { return re ? re.test(e.message) : true; } };
async function connect(opt = {}) { const m = new MockUnit(opt), u = new Unit(new MockLink(m)); await u.connect(); return { m, u }; }

// ---- layout: every firmware page is accounted for
{
  ok(uncoveredPages().length === 0, `layout: every page of PAGES[] is on a tab, a duplicate or in the not-editable list (${uncoveredPages().join(",") || "none missing"})`);
  const titles = new Set(L.PAGES.map((p) => p.title));
  ok([...PART_TABS, ...GLOBAL_TABS].every((t) => t.pages.every((p) => titles.has(p))), "layout: every tab page exists in the firmware's PAGES[]");
  ok(L.P_COUNT === 127 && L.P_E0 === 119 && L.G_COUNT === 27 && L.SOUNDS.length > 0, "layout: 127 parameters, spare ids from 119, 27 globals, L/RRY's sounds listed");
ok(!!pageByTitle("MULTI FILTER 1/2") && !!pageByTitle("MULTI FILTER 2/2") && !L.PAGES.some((p) => p.title === "VCF" || p.title === "TRIO FILTER" || p.title === "NOISE FILT"), "layout: the MULTI FILTER pages (1/2, 2/2) exist, VCF / TRIO FILTER / NOISE FILT do not");
}
// ---- descriptors that follow the sound
{
  const p = defaultPart(0);
  p.p[ID.P_ESYNC] = 0; ok(valueText(descOf(p, ID.P_ATK), 10).unit === "ms", "descriptors: ENV SYNC off: times in ms");
  ok(descOf(defaultPart(), ID.P_ATGT).names.join() === "ALL,OSC 1,OSC 2,NOISE,SUB,RING", "descriptors: ARP TARGET names are ALL, OSC 1, OSC 2, NOISE, SUB, RING");
  const lv = valueText(L.TP[0], L.TP[0].def); ok(lv.val === "0.0" && lv.unit === "dB", `value text: the MIXER LEVEL default (unity) as the unit shows it (${lv.val} ${lv.unit})`);
  const tr = valueText(L.TP[ID.P_TRIM], L.TP[ID.P_TRIM].def); ok(tr.val === "-4.0" && tr.unit === "dB" && L.TP[ID.P_TRIM].label === "TRIM" && L.TP[0].label === "LVL" && L.TP[0].def === 112 && L.TP[ID.P_TRIM].def === 104, `value text: the PATCH TRIM default as the unit shows it (${tr.val} ${tr.unit})`);
  ok(valueText(L.TP[ID.P_FREEA], 82).unit.toLowerCase().includes("khz") && valueText(L.TP[ID.P_FREEA], 0).val.startsWith("30"), "value text: the multimode CUT shows its cutoff, 30 Hz .. kHz, as the firmware formats it");
  ok(enumOrder(L.TP[ID.P_LSYNC])[0] === 0 && enumOrder(L.TP[ID.P_LSYNC]).length === 18 && enumOrder(L.TP[ID.P_SDIV]).length === 17, "value order: enums list in the order the unit's knob steps them (SYNC, DIV)");
  const dst = L.TP[ID.P_M1SRC + 1]; ok(enumOrder(dst).length === L.MD.N && enumOrder(dst).join() === [0, 1, 11, 26, 27, 28, 29, 64, 2, 38, 46, 51, 52, 53, 30, 56, 63, 31, 62, 54, 37, 39, 40, 41, 66, 4, 23, 5, 57, 58, 61, 6, 7, 59, 60, 8, 9, 65, 3, 18, 19, 55, 24, 25, 12, 13, 14, 15, 16, 17, 47, 48, 49, 50, 32, 33, 34, 35, 36, 10, 20, 21, 22, 43, 44, 45, 42].join(), "value order: the matrix DST list in the unit's grouped order (params.c MDST_ORDER: PITCH group, then MULTI CUTOFF, MULTI RES ... )");
}
// ---- the hide rule (a control that does not apply is not shown; inertReason / ginert return why, null: it applies)
{
  const mk = () => defaultPart();
  {
    const g = []; g[ID.G_DMODE] = 0;
    ok(gdescOf(g, ID.G_DMDEP).label === "MDEPTH" && ginert(g, ID.G_DMRATE) === null && ginert(g, ID.G_PINGSPREAD) === "DIGI", "hide rule: delay MODE DIGITAL: DEPTH is DEPTH, RATE live, SPREAD hidden (the plain delay has no side)");
    g[ID.G_DMODE] = 1;
    ok(gdescOf(g, ID.G_DMDEP).label === "MDEPTH" && ginert(g, ID.G_DMRATE) === null && ginert(g, ID.G_PINGSPREAD) === null, "hide rule: delay MODE PING-PONG: nothing hidden (SPREAD, the modulation)");
    for (const m of [2, 3, 9]) {   // (2026-12-02, the stereo plan: RANDOM and OCT UP are gone; a stored 2, 3 or anything past plays PING-PONG, nothing hidden)
      g[ID.G_DMODE] = m;
      ok(gdescOf(g, ID.G_DMDEP).label === "MDEPTH" && ginert(g, ID.G_DMRATE) === null && ginert(g, ID.G_PINGSPREAD) === null, `hide rule: a stored MODE ${m} plays PING-PONG: DEPTH is the modulation's, nothing hidden`);
    }
    ok(gdescOf(g, ID.G_DMODE).label === "MODE" && gdescOf(g, ID.G_DMODE).names.join() === "DIGITAL,PING-PONG" && L.DMD.full.join() === "DIGITAL,PING-PONG" && !("chance" in L.DMD), "MODE lists DIGITAL, PING-PONG; no CHANCE");
    {   // 2026-12-02: SHIM is gone: REVERB 2/2 keeps only the reverb's MIX (where it was); TYPE steps ROOM, HALL, PLATE (the stored codes 0, 2, 5)
      const sh = pageByTitle("REVERB 2/2"), rv = pageByTitle("REVERB 1/2");
      ok(sh && sh.fam === "FX" && sh.scope === "GLOBAL" && !sh.ids.includes(ID.G_SHPITCH) && !sh.ids.includes(ID.G_SHMOD) && L.PAGES.indexOf(sh) === L.PAGES.indexOf(rv) + 1 &&
         rv.ids.join() === [ID.G_RTYPE, 8, 9, 21].join(), "layout: REVERB 2/2 follows REVERB 1/2 without SHIM's PITCH and MOD; REVERB is still TYPE SIZE DAMP LOCUT");
      ok(L.GP[ID.G_RTYPE].order.join() === "0,2,5" && L.GP[ID.G_RTYPE].names[5] === "PLATE", "layout: REVERB TYPE steps ROOM, HALL, PLATE (SPRING, SHIM, RESO are gone; their codes stay)");
      const q = []; q[ID.G_RTYPE] = 3;
      ok(ginert(q, ID.G_SHPITCH) !== null && ginert(q, ID.G_SHMOD) !== null && !shimShown(q), "hide rule: PITCH and MOD are on no card (SHIM is gone)");
    }
    ok(!pageByTitle("DELAY MODE") && pageByTitle("DELAY 1/2").ids.join() === [ID.G_DMODE, 4, 5, 6].join() && pageByTitle("DELAY 2/2").ids[0] === ID.G_PINGSPREAD && pageByTitle("DELAY 2/2").ids[3] === -1 && pageByTitle("DELAY 2/2").mix.knob === 4 && pageByTitle("DELAY 2/2").mix.id === L.FXMIX.DELAY && L.FXMIX.DELAY === 35,   /* (2026-11-23: K4 the delay's one MIX, the part's P_DLY: layout "mix") */ "layout: the delay has two pages, MODE first on DELAY 1/2 and MIX last on DELAY 2/2 (no DELAY MODE page)");
    {   // 2026-12-02: a MODE change sets nothing else (the CHANCE default went with RANDOM / OCT UP)
      const h = []; h[ID.G_DMDEP] = 0;
      ok(dmdAfterMode(h, 1, 0, false).depth === null && dmdAfterMode(h, 0, 1, true).depth === null, "default: a MODE change sets no DEPTH");
    }
  }
  {   // 0.2.18, the page-order audit: the editor follows the firmware table (layout.json)
    const T = (t) => pageByTitle(t).ids;
    const lab = (t) => T(t).filter((i) => i >= 0 && i < 255).map((i) => (i >= L.XW_BASE ? L.XTP[i - L.XW_BASE] : L.TP[i]).label).join(" ");
    ok(lab("MULTI FILTER 1/2") === "CUT RES MODE SLOPE", "page order: MULTI FILTER 1/2 is CUT RES MODE SLOPE (0.2.20, owner)");
    ok(lab("MULTI FILTER 2/2") === "KTRK FLT FLT PAN" && T("MULTI FILTER 2/2")[1] === ID.P_E2FLT && T("MULTI FILTER 2/2")[2] === ID.P_LD_FLT && T("MULTI FILTER 2/2")[0] === ID.P_KTRK && T("MULTI FILTER 2/2")[3] === L.XW_BASE + 52,
       "page order: MULTI FILTER 2/2 is KTRK, ENV 2's and LFO 1's cutoff amounts, K4 the MULTI FILTER's own PAN (params.c: XW_BASE + X_FAPAN, slot 52 in ext.h) (no AMP ENV card, owner) (the ids of the DEST pages' FLT cards, one stored value each, on both pages; the unit labels them ENV 2 / LFO 1 / LFO 2)");
    ok(ID.P_KTRK === 27 && L.TP[27].label === "KTRK" && L.TP[27].min === -63 && L.TP[27].max === 63 && L.TP[27].def === 32 && L.TP[27].fmt === 27, "KEY TRK: id 27, KTRK -63..+63, default 32 (0.2.22: +51 %), format 27 (0.2.21)");
    ok(valueText(L.TP[27], 63).val === "+100" && valueText(L.TP[27], -63).val === "-100" && valueText(L.TP[27], 0).val === "0" && valueText(L.TP[27], 32).val === "+51", "KEY TRK: shown -100 .. 0 .. +100 % as the firmware formats it");
    {   const ix = (t) => L.PAGES.findIndex((p) => p.title === t), edit = ["MULTI FILTER 1/2", "MULTI FILTER 2/2"].map(ix);
      ok(edit.every((i, k) => i >= 0 && (k === 0 || i > edit[k - 1])), "page order: MULTI FILTER 1/2, then 2/2 (signal order, 0.2.21; L/RRY has no EDIT 2 page)");
      const tab = PART_TABS.find((t) => t.key === "sources").pages, ft = PART_TABS.find((t) => t.key === "filters").pages;
      ok(!tab.includes("VCF") && !tab.includes("TRIO FILTER") && !tab.includes("NOISE FILT") && !tab.some((t) => t.startsWith("MULTI FILTER")) && ft.join() === "MULTI FILTER 1/2,MULTI FILTER 2/2,TWIN FILTER,TWIN MOD,ROUTING",
         "layout (2026-11-23, the Force's keys): the SOURCES key has no filter pages; the FILTERS key holds the two filters' pages, MULTI FILTER first, then ROUTING (layout A, 2026-11-24: LAYOUT and BLEND; the BUS of each source is on its MIXER page)"); }
    ok(lab("ARP 1/3") === "MODE HOLD ORD OCT" && lab("ARP 2/3") === "RATE GATE PROB", "page order: ARP 1/3 MODE HOLD ORD OCT, ARP 2/3 RATE GATE PROB (owner 2026-11-24: no SWING on ARP, the one swing is TEMPO's)");
    ok(lab("VOICE 1/2") === "VCE PRIO DTUNE TRN" && lab("VOICE 2/2") === "GLMOD GLD TRIM BASS GUARD", "page order: VOICE 1/2 VCE PRIO DTUNE TRN (T0227: no ALLOC; 1.1: TRANSPOSE, the patch's, is K4), VOICE 2/2 GLMOD GLD TRIM BASS GUARD (owner 2026-12-02: K4 BASS GUARD; ANALOG DRIFT on ROUTING since 2026-11-26; 0.2.19: the patch trim; the mixer level is the part header's LVL)");
  }
  const r = mk(); r.p[ID.P_LSYNC] = 3; ok(inertReason(r, ID.P_LRATE) === "SYNC ON" && inertReason(r, ID.P_L2RATE) === null, "hide rule: a synced LFO's RATE is hidden");
  ok(L.MD.E1 === -100 && JSON.stringify(L.MXH.rm) === "[]", "matrix (owner 2026-11-24): no engine slot is a destination; every destination offered (2026-11-25: 56, 62 are DIRT A / B DRY; LFO 1 / 2 LEVEL and the four effect values are)");
ok(dstWhy(mk(), L.MD.RES) === null, "matrix: RES is live");
  ok(L.MD.INSA === -100 && L.MD.BUS === -100 && dstWhy(mk(), 2) === null, "matrix (L/RRY phase 51): no effect bus value among the destinations; MULTI CUTOFF is live");
  const w = mk(); ok(dstName(w, 6) === "NZPAN" && dstName(w, 12) === "O1P1" && dstName(w, 53) === "FDRV" && dstName(w, 59) === "APAN", "matrix (L/RRY phase 51): the freed numbers carry the L/RRY keys (6 NOISE PAN, 12 OSC 1's first model control; 53 DIRT A DRIVE, 59 MULTI FILTER PAN kept)");
  ok(matrixSlots(pageByTitle("MATRIX", "LFO")).map((s) => s.src).join() === "49,52,55,58,61,64,67,70,88,103,111,107" && matrixSlots(pageByTitle("MATRIX", "LFO")).map((s) => s.amt).slice(8).join() === "90,105,113,110" && matrixSlots(pageByTitle("MATRIX", "LFO")).map((s) => s.n).join() === "1,2,3,4,5,6,7,8,9,10,11,12", "matrix (owner 2026-11-24; 12 slots 2026-12-01): one MATRIX page, slots 1..8 at ids 49.., 9..12 on 88, 103, 111, 107");
  ok(L.TP[ID.P_CUT2].label === "CUTOFF" && pageByTitle("SEND FX").global === 0 && pageByTitle("SEND FX").scope === "FXSUM" && !L.PAGES.some((p) => p.title === "GLOBAL FX"), "pages: SEND FX is the part's (not global)");
}
// ---- connect, read, live edit with WATCH
{
  const { m, u } = await connect();
  ok(u.writable && u.g.length === 27 && u.nparts === 1, "connect: INFO checked against the firmware tables, the part and the globals read");
  const seen = []; u.on("param", (d) => seen.push(d));
  u.writeParam(0, ID.P_FREEA, 40); await u.idle();
  ok(m.parts[0].p[ID.P_FREEA] === 40 && u.parts[0].p[ID.P_FREEA] === 40, "edit: a slider moves the part's CUT on the unit (TRACK_PARAM)");
  ok(m.selected === 0, "edit: the unit's selected part did not change");
  m.log.length = 0; for (let v = 0; v < 50; v++) u.writeParam(0, (ID.P_FREEA + 1), v); await u.idle();
  ok(m.parts[0].p[(ID.P_FREEA + 1)] === 49 && m.log.filter((x) => x === "cmd 31").length < 50, `edit: a dragged slider sends the latest value, not every step (${m.log.filter((x) => x === "cmd 31").length} requests for 50 moves)`);
  u.writeParam(0, (ID.P_FREEA + 1), 9999); await u.idle(); ok(u.parts[0].p[(ID.P_FREEA + 1)] === 127, "edit: out of range is clamped to the descriptor's maximum");
  m.deviceTurn(0, ID.P_FREEA, 12);
  ok(u.parts[0].p[ID.P_FREEA] === 12 && seen.at(-1).byUs === false, "WATCH: a knob turned on the unit (the selected part) updates the page");
  m.deviceGlobal(L.GP.findIndex((d) => d.label === "TEMPO"), 150); ok(u.g[0] === 150, "WATCH: a global changed on the unit (TEMPO) updates the page");
  u.writeGlobal(0, 99); await u.idle(); ok(m.g[0] === 99, "edit: a global is written with SET scope 1");
  ok(typeof u.writeParamLinked === "undefined", "LINK (T0229, owner): removed: the unit has no linked writes any more");
}
// ---- an unknown firmware is read-only
{
  const m = new MockUnit(); const real = m.info.bind(m);
  m.info = () => { const a = real(); a[a.indexOf(127) >= 0 ? a.indexOf(127) : 0] = 100; return a; };
  const u = new Unit(new MockLink(m)); await u.connect();
  ok(!u.writable && /Nothing is written/.test(u.compat), "safety: a unit with another parameter count is read-only, with the reason");
  ok(await rejects(async () => u.writeParam(0, 5, 1), /Nothing is written/), "safety: writes to such a unit are refused before anything is sent");
}
// ---- patches: ONE list of 128 slots (0.2.17): a slot is its saved record, else the unit's sound at that browse position
{
  const { m, u } = await connect();
  const list = await u.listSlots();
  ok(list.length === 128 && list.every((s) => s.used !== false) && list.filter((s) => s.saved).map((s) => s.name).join() === "WARM PAD,SUB BASS,BELL,HIGH LEAD",
     "patches: 128 slots listed, every one holds a sound; four are saved (the others hold their sounds)");
  {   // slot i is L/RRY's sound at position i of its list (layout.json SOUNDS)
    const fb = unitBrowse();
    ok(list.every((s, i) => s.saved || (s.name === fb[i].name && s.cat === fb[i].cat)), "patches: every slot that is not saved lists its position's sound (name, category)");
  }
  ok((await u.unitSoundNames()).join() === L.SOUNDS.map((s) => s[0]).join(), "patches: the unit's sounds come from NAMES");
  await u.loadSlot(0, 40); { const f = unitBrowse()[40]; ok(u.parts[0].preset === f.idx && m.selected === 0, "patches: loading a slot that holds a sound of the unit loads that sound into the part"); }
  u.parts[0].p[ID.P_LEVEL] = 33; m.parts[0].p[ID.P_LEVEL] = 33; await u.saveSlot(0, 9, "MY SOUND");
  ok(u.slots[9].name === "MY SOUND" && u.slots[9].saved && m.patches.get(9).p[ID.P_FREEA] === m.parts[0].p[ID.P_FREEA], "patches: UP_STORE saves the part's own sound over a slot that held the unit's sound");
  m.parts[0].p[ID.P_LEVEL] = 77; m.parts[0].p[ID.P_PAN] = 12; await u.loadSlot(0, 9); ok(m.parts[0].p[ID.P_LEVEL] === 77 && m.parts[0].p[ID.P_PAN] === 12, "patches: a load keeps the part's LEVEL (the mixer level: a sound load never changes it), PAN and MUTE");
  { // 0.2.19: the trim is the patch's: a load sets it, a save stores it (and not the mixer level)
    m.parts[0].p[ID.P_TRIM] = 91; m.parts[0].p[ID.P_LEVEL] = 33; await u.saveSlot(0, 10, "TRIMMED");
    ok(m.patches.get(10).p[ID.P_TRIM] === 91, "patches: UP_STORE keeps the part's TRIM in the patch");
    m.parts[0].p[ID.P_LEVEL] = 58; m.parts[0].p[ID.P_TRIM] = 100; await u.loadSlot(0, 10);
    ok(m.parts[0].p[ID.P_TRIM] === 91 && m.parts[0].p[ID.P_LEVEL] === 58, "patches: a load sets the TRIM (91) and keeps the mixer LEVEL (58)");
    await u.restoreSlot(10);
  }
  await u.saveSlot(0, 9, "RENAMED 1"); ok(u.slots[9].name === "RENAMED 1" && u.slots.filter((s) => s.saved).length === 5, "patches: saving over a saved slot replaces it (no new slot)");
  await u.restoreSlot(9); ok(!u.slots[9].saved && u.slots[9].name === unitBrowse()[9].name, "patches: RESTORE: the saved sound is gone, the slot's sound is back");
  m.playing = true; ok(await rejects(() => u.saveSlot(0, 20, "X"), /stop playback/i), "patches: saving while the unit plays says to stop playback (rc 2), nothing written");
  ok(!m.patches.has(20), "patches: ... and nothing was saved");
  ok(await rejects(() => u.restoreSlot(5), /could not revert/) && m.patches.has(5), "patches: RESTORE of a saved slot while the unit plays is refused (rc 2), the record stays");
  await u.restoreSlot(20); ok(!u.slots[20].saved, "patches: RESTORE of a slot that holds its sound is rc 0 and writes nothing (even playing)");
  m.playing = false;
  ok(u.info.patchCap === 128 && u.info.caps === 63, "patches: the unit reports 128 slots (INFO tag 58 01) and caps 63");
  for (let s = 0; s < 128; s++) if (!u.slots[s].saved) await u.saveSlot(0, s, "F" + s);
  ok(u.slots.filter((x) => x.saved).length === 128, "patches: all 128 slots can be saved, one after the other (there is no full)");
  await u.saveSlot(0, 127, "LAST"); ok(u.slots[127].name === "LAST" && u.slots.every((x) => x.saved), "patches: with all 128 saved a slot is still written (over what it holds)");
  m.playing = true; ok(await rejects(() => u.restoreAll(), /could not revert/), "patches: RESTORE ALL while the unit plays is refused"); m.playing = false;
  const n = await u.restoreAll(); const fb = unitBrowse();
  ok(n === 128 && u.slots.every((x, i) => !x.saved && x.name === fb[i].name) && m.patches.size === 0, "patches: RESTORE ALL: every saved slot restored, the 128 slots hold their sounds");
  ok(await u.restoreAll() === 0, "patches: RESTORE ALL with nothing saved: nothing to do");
  { const old = new MockUnit({ savedFlags: false }); const uo = new Unit(new MockLink(old)); await uo.connect(); const l = await uo.listSlots(); ok(l.length === 128 && l.every((s) => s.saved === s.used), "patches: a unit that sends no SAVED bytes (before 0.2.17) is read with saved = used"); }
  { const old = new MockUnit({ caps: 3 }); const uo = new Unit(new MockLink(old)); await uo.connect(); ok(uo.info.patchCap === null && (await uo.listSlots()).length === 128, "patches: a unit without the capacity tag still lists its 128 slots"); }
}
// ---- MENU and MIDI learn
{
  const { m, u } = await connect();
  const items = await u.readMenu(); ok(items.length === 21 && items.some((i) => i.name === "COLOR" && i.names.length === L.PALETTES.LIST.length && i.names.join() === L.PALETTES.LIST.map((p) => p.name).join()) && items.find((i) => i.name === "TUNE").unit === "Hz" && items.find((i) => i.name === "TUNE").kind === 2 && items.find((i) => i.name === "TUNE").min === 4153 && items.find((i) => i.name === "TUNE").max === 4662 && items.find((i) => i.name === "TUNE").value === 4400, "menu: the simulated unit's 22 items (2026-11-18: no multi, part, compressor or sidechain rows; 2026-11-23 HISS, 2026-11-26 ANALOG WARMTH) with names, ranges, units and tabs as the unit describes them");
  {   // 0.2.22: TUNE (id 22) is a number in tenths (kind 2): A4 in 0.1 Hz, v14 as it is (no coarse / fine pair); the page shows it with one decimal
    const t = items.find((i) => i.id === 22);
    ok(t.kind === 2 && t.value === 4400 && t.tabName === "AUDIO" && await u.setMenu(22, 4320) === 4320 && await u.setMenu(22, 8000) === 4662 && await u.setMenu(22, 0) === 4153 && await u.setMenu(22, 4400) === 4400 && (4320 / 10).toFixed(1) === "432.0",
       "menu: TUNE is kind 2 (tenths of Hz, 4153..4662, default 4400), set and clamped as a plain v14 number");
    const g3 = L.GP[3], f = L.FMTS[g3.fk];
    ok(g3.label === "TUNE" && g3.min === 4153 && g3.max === 4662 && g3.def === 4400 && f[4400 - 4153][0] === "440.0" && f[4400 - 4153][1] === "Hz" && f[0][0] === "415.3" && f[509][0] === "466.2", "layout: the global TUNE shows 440.0 Hz (415.3 .. 466.2)");
  }
  {   // 0.2.14: GLO > MODULES (ids 28..30, tab 4 "MODULES") is offered like any MENU setting
    const mods = items.filter((i) => i.id >= 28 && i.id <= 30);
    ok(mods.length === 3 && mods.map((i) => i.name).join() === "ARP,SEQ,EFFECTS" && mods.every((i, k) => i.tabName === "MODULES" && i.tab === 4 && i.names.join() === (k < 2 ? "OFF,FOLLOWS PATCH,KEEPS RUNNING" : "OFF,PATCH,GLOBAL") && i.value === 1)
      , "menu: the MODULES switches (28..30, tab MODULES; ARP and SEQ OFF / FOLLOWS PATCH / KEEPS RUNNING, EFFECTS OFF / PATCH / GLOBAL (2026-11-22); editor_menu.c)");
    const bmn = items.find((i) => i.id === 33);
    ok(bmn && bmn.name === "BASS MONO" && bmn.tabName === "MASTER" && bmn.value === 0 && bmn.names.length === 12 && bmn.names[0] === "OFF" && bmn.names[5] === "100Hz" && bmn.names[11] === "400Hz" && await u.setMenu(33, 5) === 5 && await u.setMenu(33, 99) === 11 && await u.setMenu(33, 0) === 0, "menu: BASS MONO (33, tab MASTER, OFF + 40 .. 400 Hz) is offered and set");
    const ms = [42].map((id) => items.find((i) => i.id === id));   // 0.2.23 WIDTH (a number; tab MASTER; a device setting); 0.2.25: id 43, DRIVE, is removed
    ok(ms.every((i) => i && i.tabName === "MASTER" && i.kind === 1 && i.min === 0) && ms.map((i) => i.name).join() === "WIDTH" && ms[0].unit === "%" && ms[0].max === 200 && ms[0].value === 100 && !items.some((i) => i.id === 43 || i.name === "DRIVE")
       && await u.setMenu(42, 150) === 150 && await u.setMenu(42, 999) === 200 && await u.setMenu(42, 100) === 100, "menu: WIDTH (42, 0 .. 200 %), tab MASTER, offered and set, clamped by the unit; no DRIVE (43): the saturator is removed");
    ok(!items.some((i) => i.id === 65), "menu: no ANALOG WARMTH setting (id 65 retired: it is a patch value, FX K4, since 2026-11-26)");
    ok(await u.setMenu(30, 0) === 0 && m.menu.find((x) => x[0] === 30)[6] === 0, "menu: SENDS OFF is set");
    const rv = L.PAGES.find((p) => p.title === "REVERB 1/2"), lc = L.GP[rv.ids[3]];
    ok(rv.ids.length === 4 && lc.label === "LOCUT" && lc.def === 75 && u.g.length === L.G_COUNT, "layout: REVERB K4 is LOCUT (default 75 = 299 Hz), so the BUSES tab's REVERB card carries it");
    ok(L.GP.find((d) => d.label === "TYPE" && /PLATE/.test((d.names || []).join())) || L.GP.some((d) => (d.names || []).includes("PLATE")), "layout: REVERB TYPE offers PLATE");
  }
  const top = L.PALETTES.LIST.length - 1; ok(await u.setMenu(0, 99) === top && m.menu.find((x) => x[0] === 0)[6] === top, "menu: a value out of range comes back clamped by the unit");
  await u.readLearn(); ok(Array.isArray(u.learn) && u.learn.length === 0, "learn: the map is read (empty)");
  await u.learnSet(74, 0, ID.P_FREEA); ok(u.learn.length === 1 && u.learn[0].cc === 74 && u.learn[0].track === 0, "learn: assign CC74 to the part's CUT");
  ok(await rejects(() => u.learnSet(1, 0, 5), /never learned/), "learn: a CC the unit never learns is refused with a plain message");
  for (let cc = 2; cc < 17; cc++) await u.learnSet(cc + 40, 0, 5 + cc); ok(await rejects(() => u.learnSet(100, 0, 3), /full/), "learn: the 17th entry says the map is full");
  await u.learnClear(74); ok(u.learn.every((e) => e.cc !== 74), "learn: clear one"); await u.learnClear(null); ok(u.learn.length === 0, "learn: clear all");
}
// ---- steps
{
  const { m, u } = await connect();
  const s = await u.readSteps(0, 16); ok(s.length === 16 && s[0].n === 1 && s[0].notes[0] === 48 && s[1].time === 2, "steps: 16 steps read from the part (TRACK_STEP)");
  const w = await u.writeStep(0, 1, { ...s[1], time: 0, n: 1, notes: [60, 0, 0, 0] }); ok(w.notes[0] === 60 && m.steps[0][1].time === 0, "steps: a step written to the part (TRACK_STEP)");
}

// ---- 0.2.24: the packed matrix, the bipolar sliders
{
  const { m, u } = await connect();
  const q = m.parts[0];
  for (let i = 0; i < P_E0; i++) { const d = L.TP[i]; if (d.max > d.min && i !== ID.P_MUTE) q.p[i] = d.def < d.max ? d.def + 1 : d.def - 1; }   // a custom patch: every common value off its default
  q.p[ID.P_M1SRC] = 1; q.p[ID.P_M1SRC + 1] = 5; q.p[ID.P_M1SRC + 2] = 20;
  const custom = q.p.slice(0, P_E0);
  await u.readPart(0);
  ok(!matrixSecondShown({ eng: 0, p: Object.assign([], custom, { [ID.P_M4SRC]: 0 }) }) && matrixSecondShown({ eng: 0, p: Object.assign([], custom, { [ID.P_M4SRC]: 2 }) }),
     "matrix (0.2.24, packed): MATRIX 5-8 is shown only while slot 4 is used");
  ok(isBipolar(L.TP[ID.P_PAN]) && bipolarZero(L.TP[ID.P_PAN]) === 0 && isBipolar(L.TP[ID.P_E2FLT]) && isBipolar(L.TP[ID.P_KTRK]) && !isBipolar(L.MSTG[0]) && bipolarZero(L.MSTG[0]) === 0
     && !isBipolar(L.TP[ID.P_LEVEL]) && !isBipolar(L.TP[ID.P_ATK]) && !isBipolar(L.TP[ID.P_MUTE]) && !isBipolar(L.TP[ID.P_SUS]) && !isBipolar(L.GP[ID.G_BPM]),
     "bipolar sliders (0.2.24, 0.2.25): PAN, the depths and KEY TRK (a negative end) fill from the middle; WIDTH (0 .. 200, default 100), LEVEL, ATK, SUS, TEMPO, a switch fill from the left");
}

// ---- the new layout: tabs per part, the global column, the theme from the unit's palette
{
  const keys = PART_TABS.map((t) => t.key).join(), gk = GLOBAL_TABS.map((t) => t.key).join();
  ok(keys === "sources,filters,dirt,fx,mod,common" && PART_TABS.map((t) => t.label).join() === "SOURCES,FILTERS,DIRT,FX,MOD,COMMON", `layout (2026-11-23, owner: the Force arrangement): the patch column has the keys SOURCES FILTERS DIRT FX MOD COMMON (${keys})`);
  ok(gk === "patches,patterns,midi,midimap,settings", `layout: the unit column has the tabs PATCHES PATTERNS MIDI MIDI MAP SETTINGS; TEMPO is on ARP · SEQUENCE (${gk})`);
  const part = new Set(PART_TABS.flatMap((t) => t.pages)), glob = new Set(GLOBAL_TABS.flatMap((t) => t.pages));
  ok(["MULTI FILTER 1/2", "MULTI FILTER 2/2", "FX", "ARP 1/3", "STEP", "LFO 2 DEST", "MATRIX", "CHORUS", "DELAY 1/2", "DELAY 2/2", "REVERB 1/2", "REVERB 2/2", "MIXER: FILTER + STEREO", "MIXER: OSC 1", "ROUTING", "TEMPO"].every((t) => part.has(t)) && ["MODULES"].every((t) => glob.has(t)),   // (TEMPO on COMMON beside the ARP since 2026-11-24)
     "layout (2026-11-22): the effects, the mixer, the routing and tempo are in the patch's column, modules the unit's");
  ok([...part].every((t) => !glob.has(t)), "layout: no page is in both a part tab and the global column");
  const P = L.PALETTES;
  ok(P.LIST.length === 9 && P.LIST[P.DEFAULT].name === "ORANGE" && P.LIST.every((p) => /^#[0-9a-f]{6}$/.test(p.text) && p.c.length === 4 && /^#[0-9a-f]{6}$/.test(p.bg)), "theme: the firmware's 9 palettes (UI_PALETTES) are in layout.json, ORANGE (L/RRY's) is the default");
  const vs = [0, 2].map((k) => themeVars(P.DEFAULT, k));
  ok(vs.every((v) => /^#[0-9a-f]{6}$/.test(v["--bg"]) && /^#[0-9a-f]{6}$/.test(v["--acc"])) && vs[0]["--acc"] === P.LIST[P.DEFAULT].c[0], "theme: the part column takes its accent (the palette's A colour) from the palette");
  ok(P.LIST.every((p, i) => Math.abs(lum(themeVars(i, 0)["--fg"]) - lum(themeVars(i, 0)["--bg"])) > 0.3), "theme: text and card colours are well apart in every palette");
  ok(isDark(0) && !isDark(P.LIST.findIndex((p) => p.name === "PALE")) && !isDark(P.LIST.findIndex((p) => p.name === "MINT")), "theme: dark palettes give the dark scheme, PALE and MINT the light one");
  const { u, m } = await connect();
  const item = async () => (await u.readMenu()).find((i) => i.id === 0).value;
  ok(await item() === P.DEFAULT, "theme: the mock unit starts on the default palette (MENU id 0)");
  m.devicePalette(3); ok(await item() === 3 && palette(3).name === "COBALT", "theme: a COLOR change on the unit is read back through MENU_DESC");
  let seen = null; u.on("menu", (it) => { seen = it.find((x) => x.id === 0).value; }); await u.setMenu(0, 5); ok(seen === 5, "theme: setting COLOR from the page emits a menu event (the page re-themes at once)");
}
// ---- auto-connect (0.2.20): MIDI with SysEx already allowed -> connect at load and when the unit is plugged in later (permissions mocked)
{
  const nav = (state, boom) => { const o = { last: null, permissions: { query: async (q) => { o.last = q; if (boom) throw new TypeError("no midi"); return { state }; } } }; return o; };
  const n1 = nav("granted"); ok(await sysexGranted(n1) === true && n1.last.name === "midi" && n1.last.sysex === true, "auto-connect: permission 'granted' for midi with sysex: connect by itself (the query asks for sysex)");
  ok(await sysexGranted(nav("prompt")) === false && await sysexGranted(nav("denied")) === false, "auto-connect: 'prompt' or 'denied': no auto-connect (the Connect button stays, a click is needed for the first grant)");
  ok(await sysexGranted(nav("granted", true)) === false && await sysexGranted({}) === false, "auto-connect: no Permissions API, or a browser that does not know the name 'midi': not granted, nothing breaks");
  ok(/Connect/.test(HINT) && /SysEx/.test(HINT), "auto-connect: the plain hint tells to press Connect once");
  let timers = [], went = 0, want = true, before = 0;
  const access = { onstatechange: () => { before++; } };
  watchUnit(access, { wanted: () => want, go: () => { went++; }, delay: 600, timer: (fn, d) => { const t = { fn, d, live: true }; timers.push(t); return t; }, clear: (t) => { if (t) t.live = false; } });
  const fire = () => { for (const t of timers) if (t.live) { t.live = false; t.fn(); } };
  const ev = (name, state) => access.onstatechange({ port: { name, state, type: "output" } });
  ev("FM-1 L/RRY", "connected"); ev("FM-1 L/RRY", "connected"); fire();
  ok(went === 1 && before === 2, "auto-connect: the unit plugged in later (input and output events) connects once after the delay; the page's own statechange handler still runs");
  ev("FM-1 DUELL", "connected"); fire();
  ok(went === 2, "auto-connect: a port of any name that appears connects (2026-12-09: the Mac may keep another firmware's name; the connect asks it)");
  ev("FM-1 L/RRY", "disconnected"); fire();
  ok(went === 2, "auto-connect: a disconnect does not connect");
  want = false; ev("FM-1 L/RRY", "connected"); fire();
  ok(went === 2, "auto-connect: not wanted (already connected, or the user pressed Disconnect): no connect");
  want = true; ev("FM-1 L/RRY", "connected"); want = false; fire();
  ok(went === 2, "auto-connect: no longer wanted when the timer fires: no connect");
}
// ---- findUnit (2026-12-09): every port is asked INFO; the one answering L/RRY is the unit, whatever name the computer keeps for it
{
  const pair = (name, version, state = "connected") => {   // a device: version null = it never answers; the output's send answers on its input
    const unit = version ? new MockUnit({ version }) : null, input = { name, state, onmidimessage: null }, asked = [];
    const output = { name, state, send: async (f) => { asked.push(f[4]); if (!unit) return; const a = await unit.request([f[4], f.slice(5, -1)]); input.onmidimessage?.({ data: Uint8Array.from([240, 125, 70, 76, f[4], ...a, 247]) }); } };
    return { input, output, asked };
  };
  const access = (...ps) => ({ inputs: new Map(ps.map((p, i) => [i, p.input])), outputs: new Map(ps.map((p, i) => [i, p.output])) });
  const iac = pair("IAC Driver Bus 1", null), duell = pair("FM-1 DUELL", "L/RRY 0.2.25 bet"), other = pair("FM-1", "DUELL 1.5.1");
  const f1 = await findUnit(access(iac, other, duell), { timeout: 50 });
  ok(f1?.input === duell.input && f1.output === duell.output && /L\/RRY/.test(f1.version), "find: the unit on a port the Mac calls \"FM-1 DUELL\" is found by its answer, not its name");
  ok(other.asked.join() === "1" && iac.asked.join() === "1" && duell.asked.join() === "1", "find: every port is asked INFO only, once (no other request)");
  ok(await findUnit(access(iac, other), { timeout: 50 }) === null, "find: a unit answering DUELL, or a port that never answers: not taken (null)");
  const named = pair("FM-1 LRRY", "L/RRY 0.2.25 bet"), other2 = pair("FM-1", "DUELL 1.5.1");
  const f2 = await findUnit(access(other2, named), { timeout: 50 });
  ok(f2?.input === named.input && other2.asked.length === 0, "find: a port named L/RRY is asked first (the usual case stays quick)");
  const gone = pair("FM-1 LRRY", "L/RRY 0.2.25 bet", "disconnected");
  ok(await findUnit(access(gone), { timeout: 50 }) === null && gone.asked.length === 0, "find: a disconnected port is not asked");
  ok(duell.input.onmidimessage === null, "find: the probe lets go of every port it asked (the page's own link takes it next)");
}
// ---- 0.2.25 layout round, T0229: no pictures in the editor (curves.js is gone); the MIXER / PATCH blocks' words, the names
{
  const { existsSync } = await import("node:fs");
  ok(!existsSync(new URL("./editor/curves.js", import.meta.url)), "pictures (T0229, owner): the STEREO MASTER picture is gone from the editor (curves.js deleted)");
  const { PART, GLOBAL, MASTER } = await import("./editor/labels.js");
  ok(PART[0][0] === "LEVEL" && PART[39][0] === "PAN" && PART[40][0] === "MUTE" && PART[109][0] === "PATCH LEVEL" && PART[22][0] === "CHANCE" && !GLOBAL[17] && MASTER.WIDTH[0] === "WIDTH",
     "names: the MIXER block's LEVEL, PAN, MUTE; PATCH LEVEL; CHANCE (the arp); no shimmer DRIFT (2026-12-02); STEREO MASTER's WIDTH");
  ok([34, 35, 36].map((i) => PART[i][0]).join() === "CHORUS,DELAY,REVERB" && [15, 4, 7].map((i) => GLOBAL[i][0]).join() === "MODE,TIME,MIX",
     "names: no word twice on a card (SENDS: CHORUS DELAY REVERB; DELAY: MODE TIME MIX)");
  const { longDesc } = await import("./editor/labels.js");
  const g = []; g[ID.G_DMODE] = 0; const dDigi = longDesc(gdescOf(g, ID.G_DMDEP), "g13"); g[ID.G_DMODE] = 2; const dRand = longDesc(gdescOf(g, ID.G_DMDEP), "g13");
  ok(dDigi.label === "MOD DEPTH" && dRand.label === "MOD DEPTH", "names: the delay's depth card is MOD DEPTH (2026-12-02: a stored RANDOM plays PING-PONG, no CHANCE)");
}
// ---- cloud job I: protocol scope 2 (the extension slots), the TWIN FILTER's descriptors and hide rules, the FILTER tab's names
{
  const { X, NX, XW_BASE, xdescOf, twDesc, twinWhy, twinX, twinFlow, twinComb, dstOffered } = await import("./editor/layout.js");
  const { CMD, v14, rv14, parseInfo, xReadArgs, xWriteArgs, parseXReply } = await import("./editor/proto.js");
  const { XPART, TWIN_LONG, VALUE_NAMES, MATRIX_GROUPS, longValue, PART, longDesc } = await import("./editor/labels.js");
  const names = Object.keys(X);
  ok(NX === 64 && XW_BASE === 128 && L.XTP.length === NX && names.length === 64 && names.every((n, k) => X[n] === k) && L.XTP[NX - 1].label === "TYPE", "scope 2 layout: NX 64 slots (X63 the NOISE TYPE; ext.h), the slot numbers by name, wide ids from 128");
  {   // each slot's descriptor, as params.c XTP says (label, format, range, default, names)
    const want = [["ROUTING", 0, 8, 0, "DRIVE IN,SANDWICH,CROSS,LANES,FLT>DIRT,CHAIN,3+1,3>FLT,FOUR"], ["LINK", 0, 1, 1, "OFF,ON"], ["KTRK2", -63, 63, 0], ["ENV2", -64, 63, 0], ["LFO1", -64, 63, 0], ["LFO2", -64, 63, 0], ["LEVEL", 0, 127, 0], ["OCTAVE", 0, 2, 1, "-2,-1,0"],
      ["WAVE", 0, 3, 0, "SINE,TRI,SQUARE,PULSE"], ["BAL", -64, 63, 0], ["MODE", 0, 1, 0, "LOOP,ONCE"], ["RISE", 0, 127, 10], ["FALL", 0, 127, 70], ["CURVE", -64, 63, 0], ["SYNC", 0, 1, 0, "OFF,ON"]];
    ok(want.every(([l, mn, mx, df, nm], k) => { const d = L.XTP[k]; return d.label === l && d.min === mn && d.max === mx && d.def === df && (nm == null ? !d.names : d.names?.join() === nm); }), "scope 2 layout: the 15 slots' labels, ranges, defaults and value names are the cloud plan's (LAYOUT (2026-11-22) LINK KTRK2 ENV2 LFO1 LFO2 | LEVEL OCTAVE WAVE BAL (SUB BAL, 2026-11-23) | MODE RISE FALL CURVE SYNC)");
    ok(L.XSYNC.length === 2 && L.XSYNC[0].label === "RISE" && L.XSYNC[1].label === "FALL" && L.XSYNC.every((d) => d.min === 0 && d.max === 127 && d.fk >= 0 && valueText(d, 0).val !== valueText(L.XTP[X.X_CYRISE], 0).val),
       "scope 2 layout: CYCLE RISE and FALL with SYNC on have the note-value descriptors (XSYNC)");
    const p = defaultPart(0); p.x[X.X_CYSYNC] = 1;
    ok(xdescOf(p, X.X_CYRISE) === L.XSYNC[0] && xdescOf(p, X.X_CYFALL) === L.XSYNC[1] && xdescOf(p, X.X_SUBLVL) === L.XTP[X.X_SUBLVL] && xdescOf(defaultPart(0), X.X_CYRISE) === L.XTP[X.X_CYRISE], "scope 2 layout: xdescOf follows CYCLE SYNC for RISE and FALL only");
  }
  {   // the TWIN FILTER's one-value-two-meanings
    const p = defaultPart(0);
    const lab = (id) => twDesc(p, id).label;
    p.p[ID.P_TWTYPE] = 1; p.x[X.X_LINK] = 1;
    const a = lab(ID.P_CUT2) + "," + lab(ID.P_RES2);
    p.x[X.X_LINK] = 0; const b = lab(ID.P_CUT2) + "," + lab(ID.P_RES2);
    p.p[ID.P_TWTYPE] = L.TW.COMB; p.x[X.X_LINK] = 1; const c = lab(ID.P_CUT2) + "," + lab(ID.P_RES2);
    ok(a === "OFFSET,RES" && b === "CUTOFF,RES" && c === "TUNE,FDBK" && L.TW.COMB === 6 && twinComb(p), `TWIN labels: CUTOFF 2 is OFFSET while LINK is on, CUTOFF with LINK off, TUNE on COMB; RES 2 is RES, FDBK on COMB (${a} | ${b} | ${c})`);
    ok(descOf(p, ID.P_CUT2) === L.TW.TUNE && descOf(p, ID.P_RES2) === L.TW.FDBK && L.TW.OFFSET.min === -36 && L.TW.OFFSET.max === 36 && L.TW.CUTOFF.max === 82 && L.TW.TUNE.min === -24 && L.TW.TUNE.max === 24 && L.TW.FDBK.min === -64 && L.TW.RES.min === 0,
       "TWIN ranges: OFFSET -36..36, CUTOFF 0..82, TUNE -24..24, RES 0..127, FDBK -64..63 (descOf follows)");
    const lg = (q, id) => longDesc(descOf(q, id), id).label;
    const q = defaultPart(0); q.p[ID.P_TWTYPE] = 1;
    const e1 = lg(q, ID.P_CUT2) + "," + lg(q, ID.P_RES2); q.x[X.X_LINK] = 0; const e2 = lg(q, ID.P_CUT2); q.p[ID.P_TWTYPE] = 6; const e3 = lg(q, ID.P_CUT2) + "," + lg(q, ID.P_RES2);
    ok(e1 === "OFFSET,RESONANCE" && e2 === "CUTOFF" && e3 === "TUNE,FEEDBACK", `TWIN names (R2): the editor writes RESONANCE where the unit has RES and FEEDBACK where it has FDBK (${e1} | ${e2} | ${e3})`);
  }
  {   // the hide rules (FILTER_PAGES_PROPOSAL 5.2)
    const q = defaultPart(0), r = (t, link = 1) => { q.p[ID.P_TWTYPE] = t; q.x[X.X_LINK] = link; return [ID.P_TWTYPE, twinX(X.X_LINK), ID.P_CUT2, ID.P_RES2, twinX(X.X_ENV2), twinX(X.X_KTRK2), twinX(X.X_LFO1), twinX(X.X_LFO2), twinX(X.X_ROUTE), ID.P_DRV2, ID.P_BLEND].map((ref) => (twinWhy(q, ref) ? "-" : "x")).join(""); };
    ok(r(0) === "x----------" && r(0, 0) === "x----------", `hide rule: TYPE OFF shows TYPE alone (TWIN CUTOFF MOD and TWIN CHAIN have nothing left: ${r(0)})`);
    ok(r(1) === "xxxxxxxxxxx" && r(2) === "xxxxxxxxxxx" && r(5) === "xxxxxxxxxxx" && r(1, 0) === "xxxxxxxxxxx", "hide rule: LP .. LADDER show everything; LINK changes the label and hides nothing");
    ok(r(6) === "x-xxx-xxxxx" && r(6, 0) === "x-xxx-xxxxx", `hide rule: COMB hides LINK and KEY TRACK, nothing else (${r(6)})`);
    q.p[ID.P_TWTYPE] = 6; ok(twinWhy(q, twinX(X.X_LINK)) === "TWIN COMB" && twinWhy(q, twinX(X.X_KTRK2)) === "TWIN COMB" && inertReason(q, ID.P_CUT2) === null, "hide rule: the reason of a hidden control is TWIN COMB / TWIN OFF (the card's tooltip)");
    q.p[ID.P_TWTYPE] = 0; ok(inertReason(q, ID.P_BLEND) === "TWIN OFF" && inertReason(q, ID.P_DRV2) === "DIRT A OFF" && inertReason(q, ID.P_TWTYPE) === null && voiceWhy(q, ID.P_TWTYPE) === null, "hide rule: layout.js inertReason gives it for CUTOFF 2, RES 2, BLEND (TWIN OFF) and for id 26 DIRT A's DRIVE (DIRT A OFF, lrry_card_hidden); the TYPE is never hidden, not even by the voice mode (id 43 was ALLOCATION)");
    ok(twinFlow({ x: { [X.X_ROUTE]: 0 } }) === "A: DIRT A > MULTI | B: DIRT B > TWIN > AMP" && twinFlow({ x: { [X.X_ROUTE]: 1 } }) === "A: DIRT A > MULTI, + B > TWIN > DIRT B > AMP", "flow line: the LAYOUT names the unit draws on TWIN CHAIN (2026-11-22, lrry_voice.c LRRY_LAYOUT; re-based 2026-11-29, it still had the old SERIES / PARALLEL lines)");
  }
  // (2026-11-18, owner: the old naming check R1 (no TWIN or FILTER inside the filter cards' labels) is dropped: the 2026-10-24 rule names them TWIN CUTOFF, TWIN RES, ..)

  {   // the matrix: the new destinations and the source CYCLE by the firmware's name tables
    const dn = L.TP[ID.P_M1SRC + 1].names, sn = L.TP[ID.P_M1SRC].names;
    ok(L.MD.CUT2 === 51 && L.MD.RES2 === 52 && L.MD.DRIVE === 53 && L.MD.BLEND === 54 && L.MD.SUBLVL === 55 && L.MD.N === 67 && L.MD.S_CYCLE === 14 && dn[64] === "DRIFT" && dn[65] === "WARMTH" && dn[66] === "SUB OSC BUS" && sn[17] === "BEND" && sn[18] === "SUS" && dn.slice(51, 56).join() === "CUT2,FRES2,FDRV,FBLND,SUBLV" && sn[14] === "CYCLE",
       "matrix: destinations 51..55 CUT2 FRES2 FDRV FBLND SUBLV and the source 14 CYCLE are the firmware's names (MD_N 67 since 2026-12-07: 64 DRIFT, 65 WARMTH, 66 SUB OSC BUS; sources 17 BEND, 18 SUS)");
    ok(longValue(ID.P_M1SRC + 1, "CUT2") === "TWIN CUTOFF" && longValue(ID.P_M1SRC + 1, "FRES2") === "TWIN RES" && longValue(ID.P_M1SRC + 1, "FDRV") === "DIRT A DRIVE" && longValue(ID.P_M1SRC + 1, "FBLND") === "ROUTING BLEND" && longValue(ID.P_M1SRC + 1, "SUBLV") === "SUB OSC LEVEL" && longValue(ID.P_M1SRC, "CYCLE") === "CYCLE",
       "matrix names: TWIN CUTOFF, TWIN RES, DIRT A DRIVE (mod.c), ROUTING BLEND, SUB OSC LEVEL (2026-11-24); the source CYCLE");
    const flat = (g) => g.flatMap(([, v]) => v);
    ok([51, 52, 53, 54, 55].every((v) => flat(MATRIX_GROUPS.dst).includes(v)) && flat(MATRIX_GROUPS.src).includes(15) && new Set(flat(MATRIX_GROUPS.dst)).size === flat(MATRIX_GROUPS.dst).length, "matrix groups: the new destinations are in the FILTER and ENGINE groups, CYCLE with the envelopes, no value twice");
    const off = defaultPart(0), on = defaultPart(0); on.p[ID.P_TWTYPE] = 1;
    ok([51, 52, 53, 54].every((v) => dstWhy(off, v) === "TWIN OFF" && !dstOffered(off, v) && dstWhy(on, v) === null && dstOffered(on, v)) && dstWhy(off, 55) === null && dstOffered(off, 55), "matrix: the TWIN destinations are offered while TYPE is not OFF (the unit's mod_dst_why); SUB OSC LEVEL always");
  }
  {   // pages that name an extension slot: a page id of 128 + k is slot k, scope 2
    const pg = { ids: [XW_BASE + X.X_LINK, ID.P_CUT2, -1, XW_BASE + 3], scope: "TRACK" };
    const cs = pageControls(pg, defaultPart(0));
    ok(JSON.stringify(cs) === JSON.stringify([{ id: 1, scope: 2 }, { id: ID.P_CUT2, scope: 0 }, { id: 3, scope: 2 }]), "pages: a page id of 128 + k refers to extension slot k by scope 2 and id k");
  }
  // ---- the protocol, against the simulated unit
  {
    const { m, u } = await connect();
    ok(parseInfo(await u.req(CMD.INFO)).nx === 64 && u.hasX && u.info.nx === 64, "scope 2: INFO has the tag 59 01 NX (64)");
    ok(u.parts.every((q) => q.x.length === NX && q.x.every((v, k) => v === L.XTP[k].def)), "scope 2: the part's slots are read at connect: all at their defaults");
    let a = await u.req(CMD.GET, [2, X.X_LINK]); ok(a.length === 4 && a[0] === 2 && a[1] === 1 && rv14(a, 2) === 1, "scope 2: GET");
    a = await u.req(CMD.SET, [2, X.X_CYRISE, ...v14(55)]); ok(rv14(a, 2) === 55 && m.parts[0].x[X.X_CYRISE] === 55, "scope 2: SET stores it and echoes the value");
    a = await u.req(CMD.SET, [2, X.X_SUBLVL, ...v14(500)]); ok(rv14(a, 2) === 127 && m.parts[0].x[X.X_SUBLVL] === 127, "scope 2: SET clamps to the descriptor (500 -> 127)");
    a = await u.req(CMD.SET, [2, X.X_KTRK2, ...v14(-500)]); ok(rv14(a, 2) === -63, "scope 2: SET clamps below (-500 -> -63)");
    a = await u.req(CMD.SET, [2, 27, ...v14(9)]); ok(rv14(a, 2) === 9 && L.XTP[27].label === "STRUM" && L.XTP[27].max === 100, "scope 2: slot X27 is STRUM since item 144 (0..100 ms): 9 is stored");
    a = await u.req(CMD.SET, [2, NX - 1, ...v14(0)]);
    a = await u.req(CMD.DESC, [2, X.X_SUBOCT]);
    ok(a[0] === 2 && a[1] === X.X_SUBOCT && a[2] === L.XTP[X.X_SUBOCT].fmt && rv14(a, 3) === 0 && rv14(a, 5) === 2 && rv14(a, 7) === 1, "scope 2: DESC gives fmt, min, max, def");
    m.parts[0].x[X.X_CYSYNC] = 1; a = await u.req(CMD.DESC, [2, X.X_CYRISE]); ok(a.length > 12 && a[2] === L.XSYNC[0].fmt, "scope 2: DESC of CYCLE RISE while SYNC is on is the note-value descriptor"); m.parts[0].x[X.X_CYSYNC] = 0;
    ok(await rejects(() => u.req(CMD.GET, [2, NX]), /unexpected command/) && await rejects(() => u.req(CMD.SET, [2, 99, ...v14(1)]), /unexpected command/) && await rejects(() => u.req(CMD.DESC, [3, 0]), /unexpected command/), "scope 2: an id past NX-1 and a scope past 2 get no reply");
    a = await u.req(CMD.TRACK_PARAM, xReadArgs(0, X.X_ENV2)); ok(parseXReply(a).part === 0 && parseXReply(a).k === X.X_ENV2 && parseXReply(a).scope === 2, "scope 2: TRACK_PARAM with a trailing scope byte reads a slot of the part");
    a = await u.req(CMD.TRACK_PARAM, xWriteArgs(0, X.X_ENV2, 20)); ok(parseXReply(a).v === 20 && m.parts[0].x[X.X_ENV2] === 20, "scope 2: TRACK_PARAM writes the slot");
    a = await u.req(CMD.TRACK_PARAM, [0, ID.P_PAN]); ok(a.length === 4, "scope 2: TRACK_PARAM without a scope byte is as before");
    ok(await rejects(() => u.req(CMD.TRACK_PARAM, [0, 1, 1]), /unexpected command/) && await rejects(() => u.req(CMD.TRACK_PARAM, [0, NX, 2]), /unexpected command/), "scope 2: TRACK_PARAM with a bad scope byte or slot gets no reply");
    // the editor's side: writes, pushes, undo
    u.writeX(0, X.X_CYFALL, 33); u.writeX(0, X.X_SUBLVL, 44); await u.idle();
    ok(m.parts[0].x[X.X_CYFALL] === 33 && m.parts[0].x[X.X_SUBLVL] === 44 && u.parts[0].x[X.X_CYFALL] === 33, "scope 2: Unit.writeX goes out through TRACK_PARAM");
    u.writeX(0, X.X_SUBLVL, 9999); await u.idle(); ok(u.parts[0].x[X.X_SUBLVL] === 127 && m.parts[0].x[X.X_SUBLVL] === 127, "scope 2: the editor clamps first (9999 -> 127)");
    let ev = null; u.on("param", (d) => { if (d.scope === 2) ev = d; });
    m.watching = true; m.deviceTurnX(0, X.X_CYCURVE, -20);
    ok(u.parts[0].x[X.X_CYCURVE] === -20 && ev && ev.id === X.X_CYCURVE && ev.part === 0 && !ev.byUs, "scope 2: a CHANGED push of the selected part updates the slot (the unit's knob follows)");
    // LINK converts CUTOFF 2
    m.parts[0].p[ID.P_TWTYPE] = 1; m.parts[0].p[ID.P_FREEA] = 30; m.parts[0].p[ID.P_CUT2] = 5; m.parts[0].x[X.X_LINK] = 1; await u.readPart(0);
    u.writeX(0, X.X_LINK, 0); await u.idle();
    ok(m.parts[0].x[X.X_LINK] === 0 && m.parts[0].p[ID.P_CUT2] === 34 && u.parts[0].p[ID.P_CUT2] === 34, "scope 2: LINK off converts CUTOFF 2 from OFFSET +5 semitones to CUTOFF 34 (filter 1's knob 30, 3.8 steps rounded), and the editor reads it back");
    u.writeX(0, X.X_LINK, 1); await u.idle(); ok(u.parts[0].p[ID.P_CUT2] === 5 && m.parts[0].p[ID.P_CUT2] === 5, "scope 2: LINK on converts it back");
    // TYPE
    u.writeParam(0, ID.P_TWTYPE, 6); await u.idle();
    ok(m.parts[0].p[ID.P_TWTYPE] === 6 && u.parts[0].p[ID.P_CUT2] === 0 && u.parts[0].p[ID.P_RES2] === 0, "TWIN TYPE: entering COMB gives CUTOFF 2 (TUNE) and RES 2 (FEEDBACK) their defaults, read back by the editor");
    // PRESET / loads reset the slots; a patch keeps them
    m.parts[0].x[X.X_SUBLVL] = 77; m.parts[0].x[X.X_CYMODE] = 1; await u.saveSlot(0, 20, "SUBBY");
    m.parts[0].x[X.X_SUBLVL] = 3; await u.loadSlot(0, 20); ok(u.parts[0].x[X.X_SUBLVL] === 77 && u.parts[0].x[X.X_CYMODE] === 1, "scope 2: UP_STORE keeps the slots in the patch, UP_LOAD brings them back and the editor reads them");
    await u.loadUnitSound(0, 0); ok(u.parts[0].x.every((v, k) => v === L.XTP[k].def), "scope 2: loading one of the unit's sounds puts every slot to its default");
    // an old unit (no tag 59)
    const o = await connect({ scope2: false });
    ok(!o.u.hasX && o.u.info.nx === null && o.u.parts[0].x.every((v, k) => v === L.XTP[k].def), "scope 2: a unit without the tag: no slot is read, the defaults stand");
    ok(await rejects(async () => o.u.writeX(0, X.X_LINK, 0), /extension values/), "scope 2: Unit.writeX refuses on a unit without scope 2");
  }
}
// ---- item 144: STRUM, the CHORD card's third control (slot 27; the unit's CHORD K3): its descriptor, OFF at 0, the hide rule as the unit's (chord.c strum_acts)
{
  const { strumWhy, X: XS } = await import("./editor/layout.js");
  const { longDesc } = await import("./editor/labels.js");
  const d = L.XTP[XS.X_STRUM], ld = longDesc(d, "x27");
  const part = (chrd, voice, amode) => { const p = new Array(L.P_COUNT).fill(0); p[81] = chrd; p[ID.P_VOICE] = voice; p[ID.P_AMODE] = amode; return { p, x: [] }; };
  const menu = (arpOff, seqOff) => [{ id: 28, min: 0, value: arpOff ? 0 : 1, names: ["OFF", "ON"] }, { id: 29, min: 0, value: seqOff ? 0 : 1, names: ["OFF", "ON"] }];
  ok(XS.X_STRUM === 27 && d.label === "STRUM" && d.fmt === 0 && d.min === 0 && d.max === 100 && d.def === 0 && d.unit === "ms", "STRUM: slot 27, 0..100 ms, default 0 (layout.json from the firmware's XTP)");
  ok(valueText(ld, 0).val === "OFF" && valueText(ld, 25).val === "25" && valueText(ld, 25).unit === "ms" && ld.label === "STRUM", "STRUM: 0 shows OFF (as the unit's card), 25 shows 25 ms");
  ok(strumWhy(part(3, 0, 0), menu(0, 0)) === null && strumWhy(part(0, 0, 0), menu(0, 0)) === "CHORD OFF" && strumWhy(part(3, 1, 0), menu(0, 0)) === "VOICE ONE NOTE" &&
     strumWhy(part(3, 3, 0), menu(0, 0)) === "VOICE ONE NOTE" && strumWhy(part(3, 0, 1), menu(0, 0)) === "ARP ON" && strumWhy(part(3, 0, 1), menu(1, 0)) === null &&
     strumWhy(part(3, 0, 15), menu(0, 1)) === null && strumWhy(part(3, 0, 15), menu(0, 0)) === "ARP ON",
     "STRUM: hidden with CHORD OFF, MONO / UNISON, the arp playing; shown again with MODULES ARP OFF (SEQ OFF for the SEQUENCE mode)");
}
// ---- item 159: the editor shows the values at the MORPH fader (INFO 4F 01): what it reads is the unit's cards' value, the pushes follow a fader move on both parts,
// a write of a shown value is taken as the unit's knob takes it, the librarian's copy of a sound compares and writes the STORED Original
{
  const { m, u } = await connect({ morphView: true });
  const cut = ID.P_FREEA, rs = ID.P_FREEA + 1;   // (CUT and RES of the multimode filter)
  ok(u.info.morphView && m.watchBits === 7, "item 159: INFO tag 4F 01 read (the tags after 4B too), WATCH 7 (bit 2)");
  m.parts[0].p[cut] = 40; m.parts[0].p[rs] = 20; await u.readAll();
  m.deviceFader(0, { [cut]: 12, [rs]: -7 });
  ok(u.parts[0].p[cut] === 52 && u.parts[0].p[rs] === 13, "item 159: a fader move is pushed (CHANGED): the editor shows the sounding values");
  await u.readAll();
  ok(u.parts[0].p[cut] === 52 && u.parts[0].p[rs] === 13 && (await u.readStored(0))[cut] === 40, "item 159: a read shows the values at the fader; the STORED read (TRACK_DUMP byte 1) gives the Original");
  u.writeParam(0, cut, 60); await u.idle();
  ok(m.parts[0].p[cut] === 48 && u.parts[0].p[cut] === 60, "item 159: a write of a shown value moves the stored one by the difference (the unit's knob), the editor keeps showing what it wrote");
  const values = m.parts[0].p.slice(); values[cut] = 33;
  await loadItemIntoPartT(u, 0, { kind: "approx", name: "COPY", values });
  ok(m.parts[0].p[cut] === 33 && u.parts[0].p[cut] === 45, "item 159: the librarian's copy of a sound writes the STORED Original (33, shown 45 at this fader), not the shown value");
  const o = await connect();
  ok(!o.u.info.morphView && o.m.watchBits === 3, "item 159: a unit without the tag: WATCH answers 3, the editor reads as before");
}
console.log(fails ? `\nEDITOR WEB TESTS FAILED (${fails})` : "\neditor web tests passed");
process.exit(fails ? 1 : 0);
