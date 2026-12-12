// SPDX-License-Identifier: GPL-3.0-only
// web/editor/layout.json (tests/editordump.c) against the other, older exporter of the firmware tables (tests/descdump.c -> build/host/desc.json):
// the two are written by different code from the same tables, so a label, range, default or value name that differs between them is a bug in one of them.
//   LRRY_DESC=../build/host/desc.json node test_layout.mjs
import { readFileSync, existsSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { join, dirname } from "node:path";
const HERE = dirname(fileURLToPath(import.meta.url));
const dj = process.env.LRRY_DESC || join(HERE, "../build/host/desc.json");
const L = JSON.parse(readFileSync(join(HERE, "editor/layout.json"), "utf8"));
let fails = 0;
const ok = (c, what) => { console.log(`${what.padEnd(104)} ${c ? "ok" : "FAIL"}`); if (!c) fails++; };
if (!existsSync(dj)) console.log("layout vs desc.json: no build/host/desc.json (run host_tests.sh editorjson)   skip");
else {
const D = JSON.parse(readFileSync(dj, "utf8"));
const same = (a, b) => a.label === b.label && a.fmt === b.fmt && a.min === b.min && a.max === b.max && a.def === b.def && JSON.stringify(a.names) === JSON.stringify(b.names) && (a.unit || "") === (b.unit || "");
const diff = (xs, ys) => xs.map((x, i) => (same(x, ys[i]) ? null : `${i}:${x.label}`)).filter(Boolean);
ok(L.P_COUNT === D.P_COUNT && L.G_COUNT === D.G_COUNT && L.P_E0 === D.P_E0 && L.NSTEP === D.NSTEP, "counts: P_COUNT, G_COUNT, P_E0, NSTEP equal descdump's");
{ const d = diff(L.TP, D.TP); ok(d.length === 0, `track parameters: all ${D.P_E0} descriptors equal descdump's ${d.length ? "(differ: " + d.join(" ") + ")" : ""}`); }
{ const d = diff(L.GP, D.GP); ok(d.length === 0, `global parameters: all ${D.G_COUNT} descriptors equal descdump's ${d.length ? "(differ: " + d.join(" ") + ")" : ""}`); }
// NX is 64 (X0 .. X27 as L/RRY 1.1, X28 .. X63 the L/RRY voice; firmware/src/ext.h)
{ const d = diff(L.XTP, D.XTP), x = diff(L.XSYNC, D.XSYNC); ok(L.NX === 64 && D.XTP.length === L.NX && d.length === 0 && x.length === 0, `extension slots: all ${D.XTP.length} descriptors and the 2 note-value ones equal descdump's (cloud job I) ${d.length || x.length ? "(differ: " + d.concat(x).join(" ") + ")" : ""}`); }
// the knob order of every enum equals descdump's SHOWN (param_turn from the left end)
{
  const bad = [];
  for (const [scope, idx, names] of D.SHOWN) {
    const d = scope ? L.GP[idx] : L.TP[idx];
    if (!d.order || JSON.stringify(d.order.map((v) => d.names[v - d.min])) !== JSON.stringify(names)) bad.push(`${scope}:${idx}`);
  }
  ok(bad.length === 0, `enum order: ${D.SHOWN.length} enums step in descdump's SHOWN order ${bad.length ? "(differ: " + bad.join(" ") + ")" : ""}`);
}
// every value text equals the firmware's own formatting for the percentage descriptors descdump prints
{
  const bad = [];
  for (const [scope, idx, v, , text] of D.PCT) {
    const d = scope ? L.GP[idx] : L.TP[idx]; if (d.fk < 0) { bad.push(`${scope}:${idx}`); continue; }
    if (L.FMTS[d.fk][v - d.min][0] !== text) bad.push(`${scope}:${idx}@${v}`);
  }
  ok(bad.length === 0, `value text: ${D.PCT.length} formatted percentages equal descdump's ${bad.length ? "(differ: " + bad.slice(0, 6).join(" ") + ")" : ""}`);
}
// each page id is a real parameter of its scope
{
  const bad = L.PAGES.filter((pg) => pg.ids.some((id) => id >= 0 && pg.scope !== "STEP" && pg.scope !== "TRK" && id >= (pg.scope === "GLOBAL" ? L.G_COUNT + 7 : L.P_COUNT) && !(pg.scope === "TRACK" && id >= L.XW_BASE && id < L.XW_BASE + L.NX) && pg.graph !== "TRK" && pg.graph !== "ROLL")).map((p) => p.title);
  ok(bad.length === 0, `pages: every parameter id of PAGES[] is inside its table ${bad.join(" ")}`);
}
// 0.2.25 layout round (owner): STEREO MASTER (K1 BASS MONO = G_BM, K2 WIDTH = G_WD) where WIDTH and MASTER were, then COMPRESSOR (K1 RATIO, OFF its lowest value, K2 THRESH, K3 ATTACK,
// K4 RELEASE; L/RRY: the COMPRESSOR is gone, only STEREO MASTER stays); the pseudo ids past the stored globals (G_BM = G_COUNT, G_CT .. G_CL, G_WD), the cards the editor shows from MENU settings 33, 42 and 34..37
{ const sm = L.PAGES.find((p) => p.title === "MIXER: FILTER + STEREO"), cp = L.PAGES.find((p) => p.title === "COMPRESSOR"), sh = L.PAGES.findIndex((p) => p.title === "MIXER: DIRT B"), d = L.MASTER, c = L.COMP, m = L.MSTG;
  const fv = (q, v) => L.FMTS[q.fk][v - q.min].join("|");
  ok(sm && sm.fam === "GLO" && sm.scope === "GLOBAL" && sm.graph === "NONE" && L.PAGES.indexOf(sm) === sh + 1 && sm.ids.join() === [-1, -1, L.ID.G_WD, L.ID.G_BM].join() && sm.part1?.id === L.XW_BASE + 52 && sm.part2?.id === L.XW_BASE + 53 /* (ext.h X_FAPAN, X_FBPAN) */ && L.ID.G_BM === L.G_COUNT && L.ID.G_WD === L.G_COUNT + 5
     && d.label === "BMONO" && d.min === 0 && d.max === 11 && d.def === 8 && d.fk >= 0 && fv(d, 0) === "OFF|" && fv(d, 1) === "40|Hz" && fv(d, 5) === "100|Hz" && fv(d, 8) === "200|Hz" && fv(d, 11) === "400|Hz"
     && m.length === 1 && m[0].label === "WIDTH" && m[0].max === 200 && m[0].def === 100 && m[0].min === 0 && fv(m[0], 0) === "0|%" && fv(m[0], 100) === "100|%" && fv(m[0], 200) === "200|%"
     && !L.PAGES.some((p) => p.title === "WIDTH" || p.title === "MASTER" || p.title === "COMP" || p.title === "SATURATOR" || p.title === "BASS MONO" || p.title === "STEREO MASTER") && L.ID.G_SD === undefined && L.GP.length === L.G_COUNT,
    "pages: MIXER: FILTER + STEREO (layout A, owner 2026-11-24; was STEREO MASTER): GLO, GLOBAL scope, after MIXER: DIRT B: K1 K2 the part's MULTI and TWIN FILTER PAN, K3 WIDTH 0 .. 200 %, default 100, K4 BASS MONO OFF / 40 .. 400 Hz, default 200 Hz; no WIDTH, MASTER, COMP or STEREO MASTER page; GP keeps the stored globals only");
  ok(!cp && L.COMP === undefined && !L.PAGES.some((p) => p.graph === "COMP") && !L.PAGES.some((p) => p.scope === "GLOBAL" && p.ids.includes(L.G_COUNT + 1)),   // (GLOBAL-scope pages only: a track page holds track id 28, also one on GLO since layout A: VOICE 1/2)
     "pages: no COMPRESSOR page and no COMP table (L/RRY has no compressor; WIDTH and BASS MONO are on MIXER: FILTER + STEREO)"); }
ok(L.FMTS.every((t) => t.every((x) => Array.isArray(x) && typeof x[0] === "string" && typeof x[1] === "string")) && L.FMTS.length > 20, `value text: ${L.FMTS.length} formatted value tables, every entry a [text, unit] pair`);
}
// ---- 0.2.25 (owner: "VCE touches the POLY/MONO switch row, UNI touches PRIO"): in a real browser (headless Chrome, the simulated unit): no two neighbouring controls of a card touch or
// overlap (a gap of 4 px at least), no control reaches out of its own cell, no label touches its control; no long label pushes its value to another line (at most two lines, never cut).
// T0229 (owner: "NO scrolling"): the OVERFLOW test: at the rooms a browser leaves on a 1920 x 1080, 1440 x 900 and 1280 x 720 screen (1920 x 940, 1440 x 780, 1280 x 600 inside the
// browser), every part tab (with the most controls each card can show: UNISON with GLIDE, INSERT on, DUCK PUMP, EQ, shimmer, PING-PONG, the compressor on) and every
// GLOBAL tab fits its column at its natural size (the column's own 90 % safety switched off): no page scroll bar, no column that would scroll, no tab strip wider than its column, no element
// cut. The exceptions are lists and views that scroll by nature: the PATCHES list of 128, the piano roll's grid, the full-page editors
// comes later). Below 1260 x 600 the page is scaled, never scrolled. Skipped without Chrome
const ONLY = process.env.LAYOUT_ONLY;   // (a shortcut while working: LAYOUT_ONLY=lists or structure runs only that browser part)
if (!ONLY) await spacing();
if (!ONLY || ONLY === "structure") await structure();
if (!ONLY || ONLY === "lists") await lists();
if (!ONLY || ONLY === "linked") await linked();
console.log(fails ? `\nLAYOUT TESTS FAILED (${fails})` : "\nlayout tests passed");
process.exit(fails ? 1 : 0);

async function spacing() {
  const { launch, CHROME } = await import("./cdp.mjs");
  if (!CHROME) { console.log("spacing / overflow: no Chrome found   skip"); return; }
  const http = await import("node:http"), { readFile } = await import("node:fs/promises"), { extname, normalize } = await import("node:path");
  const MIME = { ".js": "text/javascript", ".json": "application/json", ".html": "text/html", ".css": "text/css", ".png": "image/png", ".svg": "image/svg+xml" };
  const server = http.createServer(async (req, res) => { try { let p = decodeURIComponent(new URL(req.url, "http://x").pathname); if (p.endsWith("/")) p += "index.html"; const f = normalize(join(HERE, p)); if (!f.startsWith(HERE)) throw 0; const b = await readFile(f); res.writeHead(200, { "content-type": MIME[extname(f)] || "application/octet-stream" }); res.end(b); } catch { res.writeHead(404); res.end(); } });
  await new Promise((r) => server.listen(0, "127.0.0.1", r));
  let c = await launch();
  const E = (x) => c.eval(x);
  // the spacing check, in the page: [text] for every pair of visible sibling controls closer than 4 px, and every control that leaves its cell
  const CHECK = `(() => {
    const out = [], vis = (el) => el.offsetParent && getComputedStyle(el).visibility !== 'hidden' && el.getBoundingClientRect().width > 0;
    const name = (el) => (el.querySelector('.lab')?.textContent || el.querySelector('select')?.getAttribute('aria-label') || el.textContent || '').trim().slice(0, 24);
    const where = (el) => (el.closest('section')?.querySelector('h3 .ttl, h3')?.textContent || '').trim().slice(0, 24);
    const pairs = (els) => { for (let i = 0; i < els.length; i++) for (let j = i + 1; j < els.length; j++) {
      const a = els[i].getBoundingClientRect(), b = els[j].getBoundingClientRect();
      const vy = Math.min(a.bottom, b.bottom) - Math.max(a.top, b.top), vx = Math.min(a.right, b.right) - Math.max(a.left, b.left);
      if (vy > 0 && Math.max(b.left - a.right, a.left - b.right) < 4 && vx <= 0 + 4) out.push(where(els[i]) + ': ' + name(els[i]) + ' | ' + name(els[j]) + ' (' + Math.round(Math.max(b.left - a.right, a.left - b.right)) + ' px apart)');
      else if (vx > 0 && vy > -4 && Math.max(b.top - a.bottom, a.top - b.bottom) < 4) out.push(where(els[i]) + ': ' + name(els[i]) + ' over ' + name(els[j]) + ' (' + Math.round(Math.max(b.top - a.bottom, a.top - b.bottom)) + ' px apart)');
    } };
    for (const g of document.querySelectorAll('#main .grid, #main .fgrid, #main .hgrid, #main .mrow, #main .scgrid, #main .fseg, #main .fbeside, .colhead .rowhead')) {   // (.fgrid: the Force pages; .fseg / .fbeside: the SOUND page's lines, 2026-11-23)
      if (!vis(g)) continue;
      const kids = [...g.children].filter((x) => vis(x) && !x.classList.contains('gone'));
      pairs(g.closest('.gpage') ? kids.map((x) => x.querySelector?.('.segs, select, .slider') ?? x) : kids);   // (the grid page, 2026-11-24: its places touch by design; their controls must not)
    }
    for (const cell of document.querySelectorAll('#main .cell')) {
      if (!vis(cell) || cell.classList.contains('gone')) continue;
      const r = cell.getBoundingClientRect(), inline = !!cell.closest('.hgrid') || cell.classList.contains('bare');
      for (const k of cell.querySelectorAll('.segs, select, .slider, .seg' + (inline ? '' : ', .top'))) { const q = k.getBoundingClientRect(); if (q.width && (q.right > r.right + (cell.matches('.gpage .cell.wx') && k.matches('select') ? 15 : 0.5) || q.left < r.left - 0.5)) out.push(where(cell) + ': ' + name(cell) + ' reaches out of its cell'); }   // (.wx: the grid page's drop-downs a little wider than their place, at most 15 px into the next, 2026-11-24; the pairs check still keeps 4 px to the next control)
      const top = cell.querySelector('.top'), ctl = cell.querySelector('.segs, select, .slider');
      if (!inline && top && ctl && top.getBoundingClientRect().height) { const t = top.getBoundingClientRect(), q = ctl.getBoundingClientRect(); if (q.top < t.bottom + 2) out.push(where(cell) + ': ' + name(cell) + ' label touches its control (' + Math.round(q.top - t.bottom) + ' px)'); }
      if (inline) { const l = cell.querySelector('.lab'), v = cell.querySelector('.right'); for (const x of [l, v]) if (x && ctl && x.getBoundingClientRect().width) { const a = x.getBoundingClientRect(), q = ctl.getBoundingClientRect(); if (Math.max(q.left - a.right, a.left - q.right) < 4) out.push(where(cell) + ': ' + name(cell) + ' text touches its control'); } }
      const lab = cell.querySelector('.top .lab'), right = cell.querySelector('.top .right');
      if (cell.closest('.fseg, .fbeside, .moretop .fgrid, .mxgrid') && lab && right && ctl && right.getBoundingClientRect().width > 0) {   // (the SOUND page, owner 2026-11-23: the label has the first line, the value sits right of its bar)
        const l = lab.getBoundingClientRect(), v = right.getBoundingClientRect(), q = ctl.getBoundingClientRect();
        if (v.top < l.bottom - 2) out.push(where(cell) + ': ' + name(cell) + ' value on its label');
        if (right.textContent.trim() && v.left < q.right + 2 && v.right > q.left && v.top < q.bottom && v.bottom > q.top) out.push(where(cell) + ': ' + name(cell) + ' value on its bar');
      } else if (!inline && lab && right && right.getBoundingClientRect().width > 0) {
        const l = lab.getBoundingClientRect(), v = right.getBoundingClientRect(), lh = parseFloat(getComputedStyle(lab).lineHeight) || 14;
        if (v.top > l.top + lh * 0.6) out.push(where(cell) + ': ' + name(cell) + ' value pushed under its label (' + Math.round(v.top - l.top) + ' px down)');
        if (v.left < l.right - 0.5) out.push(where(cell) + ': ' + name(cell) + ' value over its label');
      }
      if (lab && lab.textContent) {
        const l = lab.getBoundingClientRect(), lh = parseFloat(getComputedStyle(lab).lineHeight) || 14;
        if (Math.round(l.height / lh) > 2) out.push(where(cell) + ': ' + name(cell) + ' label on more than two lines (' + Math.round(l.height / lh) + ')');
        if (lab.scrollWidth > lab.clientWidth + (window.__app.zoom < 1 ? 8 : 1)) out.push(where(cell) + ': ' + name(cell) + ' label cut or a word too long for its cell (page zoom < 1 allows 8 px: the browser lays zoomed text out a little wider, e.g. EQ MID FREQUENCY 64 in 60 at 0.81) (' + lab.scrollWidth + ' in ' + lab.clientWidth + ')');
      }
    }
    return JSON.stringify([...new Set(out)]);
  })()`;
  // the overflow check, in the page: every column body, every element that clips or scrolls (except the lists that scroll by nature), the tab strips, the page itself
  const FIT = `(() => {
    window.__app.fitNow();   // (owner, sizing policy: the editor's own scaling is on: a tab is scaled to 85 % at most; one that still needs more scrolls: reported as SCROLL, allowed below Full HD)
    const out = [], vis = (el) => !!el.offsetParent || el === document.body;
    const de = document.documentElement;
    if (de.scrollHeight > innerHeight + 1 || de.scrollWidth > innerWidth + 1 || document.body.scrollHeight > document.body.clientHeight + 1) out.push('the page scrolls (' + de.scrollWidth + ' x ' + de.scrollHeight + ' in ' + innerWidth + ' x ' + innerHeight + ')');
    for (const [i, col] of window.__app.cols.entries()) {
      if (!col || !vis(col.col)) continue;
      const tab = col.body.dataset.tab, nm = (i < 2 ? 'PART ' + (i + 1) : 'GLOBAL') + ' ' + tab;
      if (col.strip.scrollWidth > col.strip.clientWidth + 1) out.push(nm + ': the tab strip needs ' + col.strip.scrollWidth + ' px, has ' + col.strip.clientWidth);
      if (col.body.querySelector('.opsopen')) continue;
      if (col.body.scrollHeight > col.body.clientHeight + 1) out.push('SCROLL ' + nm + ': needs ' + col.body.scrollHeight + ' px, has ' + col.body.clientHeight + ' (zoom ' + (col.body.firstElementChild?.style.zoom || '1') + ')');
      for (const el of col.col.querySelectorAll('*')) {
        if (!vis(el) || el.closest('.plist, .rscroll, .rruler, .rkeys, .lscroll, .rgrid, .pats')) continue;
        const ov = getComputedStyle(el); if (!/(auto|hidden|scroll)/.test(ov.overflowX + ov.overflowY)) continue;
        if (el.matches('.cell .right, .cell .lab, select, input, .pname, .unit, .msg, .tabs, .colbody') || ov.textOverflow === 'ellipsis') continue;
        if (el.scrollHeight > el.clientHeight + 1 || el.scrollWidth > el.clientWidth + 1) out.push(nm + ': ' + (el.className || el.tagName) + ' cut or scrolling (' + el.scrollWidth + ' x ' + el.scrollHeight + ' in ' + el.clientWidth + ' x ' + el.clientHeight + ')');
      }
    }
    return JSON.stringify(out);
  })()`;
  // room / need of each column: the tab's natural height; a tab that fills its column by design: the piano roll ("fills": its grid scrolls inside), PATCHES ("list": the 128 slots
  // scroll inside), PATTERNS (the rows' natural height)
  const ROOM = `JSON.stringify(window.__app.cols.map((col) => { if (!col || !col.col.offsetParent) return null; const b = col.body, cs = getComputedStyle(b), pad = parseFloat(cs.paddingTop) + parseFloat(cs.paddingBottom), H = (e) => e.getBoundingClientRect().height;
    let t = b.firstElementChild, need;
    if (t?.classList.contains('rolltab')) need = 'fills';
    else if (t?.classList.contains('gbody') && !t.firstElementChild?.classList.contains('tabbody')) {
      const w = t.firstElementChild;
      if (w?.classList.contains('patches') || w?.querySelector('.pats')) need = 'list';   // (the PATTERNS list of 32 scrolls inside, like the 128 patches)
      else if (w?.classList.contains('patwrap')) { const kids = [...w.children]; need = kids.reduce((n, k) => n + (k.classList.contains('patlist') ? Math.max(0, ...[...k.children].map((r) => r.getBoundingClientRect().bottom)) - k.getBoundingClientRect().top + 2 : H(k)), 0) + 4 * (kids.filter((k) => H(k) > 0).length - 1); }
      else need = [...t.children].reduce((n, k) => n + H(k), 0);
    } else { if (t?.classList.contains('gbody')) t = t.firstElementChild; need = H(t); }
    return [b.dataset.tab, Math.round(b.clientHeight - pad), typeof need === 'number' ? Math.ceil(need) : need]; }))`;
  const worst = (p) => `(() => { const u = window.__app.unit; for (const [id, v] of [[37, 3], [38, 20], [91, 0], [83, 0], [102, 0], [17, 1], [43, 1]]) u.writeParam(${p}, id, v); return u.idle().then(() => true); })()`;
  const SIZES = [[1920, 940, "1920 x 1080"], [1440, 780, "1440 x 900"], [1280, 600, "1280 x 720"], [1024, 560, "1024 x 640"]];
  const scrolled = [];
  const table = [];
  for (const [W, H, screen] of SIZES) {
    if (screen !== SIZES[0][2]) { await c.close(); c = await launch(); }   // (a fresh browser for each size: a second navigation now and then stalls headless Chrome)
    await c.open(`http://127.0.0.1:${server.address().port}/editor/?mock=1`, W, H);
    await c.until("window.__app && window.__app.unit && window.__app.mock");
    await c.sleep(500);
    { const lg = JSON.parse(await E(`(() => { const i = document.querySelector('#top .hdr').getBoundingClientRect(), t = document.getElementById('top'), k = t.getBoundingClientRect(); return JSON.stringify([Math.round(i.width), Math.round(i.height), t.scrollWidth <= t.clientWidth + 1, [...t.children].every((e) => e.tagName === "IMG" || !e.offsetParent || e.getBoundingClientRect().height < k.height + 1), Math.round(k.height)]); })()`)), want = null;
      const z = await E(`window.__app.zoom`), lh = lg[1], lw = lg[0];
      ok(lh >= 56 - 1 && (screen !== "1920 x 1080" || lh === 84) && lg[2] && lg[3], `logo ${screen}: ${lw} x ${lh} px as drawn (page scale ${(+z).toFixed(2)}; want 84 at Full HD, never under 56), top bar ${lg[4]} px high, nothing clipped`);
      // the unit's pages can always be opened (owner 2026-11-24: no PARTS / GLOBAL switch): the header's PATCHES and SETTINGS tabs are on the screen and show them under the header row
      for (const k of ["patches", "settings"]) {
        const b = JSON.parse(await E(`(() => { const b = document.querySelector('.col.part > .tabs .tab[data-key="${k}"]'), r = b?.getBoundingClientRect(); return JSON.stringify(!!b && !!b.offsetParent && r.right <= innerWidth + 1 && r.left >= 0 && r.bottom <= innerHeight); })()`));
        ok(b, `${k.toUpperCase()} ${screen}: its tab is on the screen`);
        if (b) { await E(`document.querySelector('.col.part > .tabs .tab[data-key="${k}"]').click(); true`); await c.sleep(150); ok(await E(`getComputedStyle(document.querySelector('.col.glob')).display !== 'none' && !!document.querySelector('.col.part > .tabs').offsetParent`), `${k.toUpperCase()} ${screen}: its tab shows the unit's page under the header row`); }
      }
      await E(`window.__app.setPartTab(0, 'sound'); true`); await c.sleep(150); }
    const bad = new Set(), over = new Set(), need = new Map();
    const note = (k, room, n) => { const x = need.get(k); if (!x || typeof n !== 'number' || n > x[1]) need.set(k, [room, n]); };
    await E(`${worst(0)}.then(() => { const u = window.__app.unit; u.writeGlobal(24, 3); u.writeGlobal(15, 1); return u.idle(); }).then(() => window.__app.unit.readMenu()).then(() => true)   // (menu 35, the compressor RATIO, is gone)`);
    await c.sleep(300);
    // L/RRY's one voice; every part tab
    {
      const en = "L/RRY";
      for (const tab of ["osc1", "osc2", "snr", "filters", "routing", "dirt", "sends", "chorus", "delay", "reverb", "ampenv", "filterenv", "cycle", "lfo1", "lfo2", "lfodest", "matrix", "common", "arp", "seq"]) {   // (2026-11-23: every tab of the Force's keys)
        await E(`window.__app.setPartTab(0, null, '${tab}'); true`); await c.sleep(tab === "osc1" ? 450 : 200);
        for (const x of JSON.parse(await E(CHECK))) bad.add(`${en} ${tab}: ${x}`);
        for (const x of JSON.parse(await E(FIT))) { over.add(`${en}: ${x}`); if (process.env.LAYOUT_DEBUG) console.log(x, await E(`innerWidth + 'x' + innerHeight + ' sl=' + getComputedStyle(document.documentElement).getPropertyValue('--sl') + ' cells=' + [...window.__app.cols[0].body.querySelectorAll('.card .cell:not(.gone)')].slice(0, 7).map((c) => Math.round(c.getBoundingClientRect().height) + '/' + Math.round(c.querySelector('.top').getBoundingClientRect().height) + '/' + c.querySelector('.right').textContent).join(' ') + ' z=' + document.body.style.zoom`), await E(`[...window.__app.cols[0].body.querySelectorAll('.card')].map((c) => c.querySelector('.ttl')?.textContent + ' ' + Math.round(c.getBoundingClientRect().height) + ' [' + [...c.querySelectorAll('.cell:not(.gone) .lab')].map((l) => l.textContent + (l.getBoundingClientRect().height > 16 ? '(2)' : '')).join(',') + ']').join(' | ')`)); }
        const r = JSON.parse(await E(ROOM)); for (const k of [0, 1]) if (r[k]) note(tab.toUpperCase(), r[k][1], r[k][2]);
      }
    }
    // the GLOBAL column's tabs (below 1500 px: the GLOBAL view)
    for (const g of ["patches", "patterns", "midi", "settings"]) {
      await E(`window.__app.setGlobalTab('${g}', true); true`); await c.sleep(g === "settings" || g === "patches" ? 800 : 400);
      if (g === "patterns") { await E(`[...document.querySelectorAll('.col.glob button')].find((b) => b.textContent === 'Load from unit')?.click(); true`); await c.sleep(1500); }
      if (g === "patches") { await E(`document.querySelector('.plist li[data-slot]')?.click(); true`); await c.sleep(300); }
      for (const x of JSON.parse(await E(CHECK))) bad.add(`GLOBAL ${g}: ${x}`);
      for (const x of JSON.parse(await E(FIT))) over.add(x);
      const r = JSON.parse(await E(ROOM)); if (r[2]) note(`GLOBAL ${g.toUpperCase()}`, r[2][1], r[2][2]);
    }
    await E(`window.__app.setView('parts'); true`);
    ok(bad.size === 0, `spacing ${screen} (room ${W} x ${H}): no two neighbouring controls closer than 4 px, no control out of its cell, no label on its control; every value on its label's first line, labels at most two lines, nothing cut${bad.size ? "\n    " + [...bad].slice(0, 14).join("\n    ") : ""}`);
    for (const x of [...over]) if (/(^|: )SCROLL /.test(x) && screen !== "1920 x 1080") { over.delete(x); scrolled.push(`${screen}: ${x.replace(/^.*?SCROLL /, "")}`); }
    ok(over.size === 0, `overflow ${screen} (room ${W} x ${H}): every part tab and every GLOBAL tab fits its column, no tab strip scrolls, no page scroll bar${over.size ? "\n    " + [...over].slice(0, 14).join("\n    ") : ""}`);
    table.push([screen, need]);
  }
  console.log("\ntabs that scroll as the last resort (need more than 85 % scaling gives), below Full HD:\n  " + (scrolled.length ? [...new Set(scrolled)].join("\n  ") : "none"));
  console.log("\nfit (room / need in px, the most any tab needs; scale used = min(1, room/need), at least 0.85):");
  for (const [screen, need] of table) console.log(`  ${screen.padEnd(12)} ${[...need].map(([k, [r, n]]) => `${k} ${r}/${n}${n > r ? " x" + Math.max(0.85, r / n).toFixed(2) : ""}`).join(", ")}`);
  // below the smallest room: the page is drawn smaller, never scrolled
  await c.size(1100, 540); await c.sleep(400);
  const sc = JSON.parse(await E(`JSON.stringify({ z: window.__app.zoom, sh: document.documentElement.scrollHeight, sw: document.documentElement.scrollWidth, ih: innerHeight, iw: innerWidth })`));
  ok(sc.z < 1 && sc.sh <= sc.ih + 1 && sc.sw <= sc.iw + 1, `below the minimum (1100 x 540 inside the browser): the page is scaled (${sc.z.toFixed(2)}) and does not scroll`);
  // the matrix: all eight slots, always, one list (owner: the editor does not mirror the unit's packing)
  await c.size(1920, 940); await c.sleep(300);
  await E(`(() => { const u = window.__app.unit; for (let k = 0; k < 8; k++) u.writeParam(0, 49 + 3 * k, 0); return u.idle().then(() => true); })()`);
  await E(`window.__app.setPartTab(0, 'matrix'); true`); await c.sleep(300);
  const mx = JSON.parse(await E(`JSON.stringify(((m) => ({ rows: m.querySelectorAll('.mrow:not(.mhead)').length, cards: window.__app.cols[0].body.querySelectorAll('.card.matrix').length, titles: [...m.querySelectorAll('h3')].map((x) => x.textContent) }))(window.__app.cols[0].body.querySelector('.card.matrix')))`));
  ok(mx.rows === 12 && mx.cards === 1 && mx.titles.length === 0, `matrix: one list of 12 slots (owner 2026-12-01) with every slot empty (no MATRIX 1-4 / 5-8 cards, no title) (${mx.rows} rows, ${mx.cards} card)`);   // (the MATRIX tab, owner 2026-11-24)
  // ---- cloud job I: the FILTER tab (FILTER_PAGES_PROPOSAL 3), SUB OSC, CYCLE ENV, STEPS, the tab strip on one line
  {
    await c.size(1280, 600); await c.sleep(300);
    const U = (x) => E(`(async () => { const u = window.__app.unit; ${x}; await u.idle(); window.__app.refresh(); return true; })()`);
    const cardsOf = async (tab, part = 0) => { await E(`window.__app.setPartTab(${part}, null, '${tab}'); true`); await c.sleep(250); return JSON.parse(await E(`JSON.stringify([...((b) => b.querySelector('.fpage[data-sub="${tab}"]') ?? b)(window.__app.cols[${part}].body).querySelectorAll('.card')].filter((x) => !x.hidden && x.offsetParent).map((x) => ({ t: x.querySelector('h3 .ttl')?.textContent ?? '', labs: [...x.querySelectorAll('.cell:not([hidden]) .lab')].map((l) => l.textContent), flow: x.querySelector('.flow')?.textContent ?? null })))`)); };
    const labs = (cs, t) => cs.find((x) => x.t === t)?.labs.join();
    {   // 2026-11-23/24 (owner: one SOUND page; the header's tabs SOUND, MATRIX, ARP · SEQUENCE, PATCHES, SETTINGS): the tabs, the sections, each box's controls in its lines
      const n = "L/RRY";
      await U(`u.writeParam(0, 43, 0)`);
      const st = JSON.parse(await E(`JSON.stringify((() => { const s = window.__app.cols[0].strip, t = [...s.querySelectorAll('[role=tab]')]; return { sw: s.scrollWidth, cw: s.clientWidth, tops: [...new Set(t.map((x) => Math.round(x.getBoundingClientRect().top)))], keys: t.map((x) => x.dataset.key), names: t.map((x) => x.textContent), w: t.map((x) => Math.round(x.getBoundingClientRect().width)), last: Math.round(t.at(-1).getBoundingClientRect().right), right: Math.round(s.getBoundingClientRect().right) }; })())`));
      ok(st.tops.length === 1 && st.sw <= st.cw && st.last <= st.right && st.keys.join() === "sound,matrix,more,patches,settings" && st.names.join() === "SOUND,MATRIX,ARP · SEQUENCE,PATCHES,SETTINGS",
        `tabs / ${n} 1280 px: one line, ${st.names.join(" ")} in order (${st.keys.length} tabs, ${st.w.reduce((a, b) => a + b, 0)} px of tabs in a strip of ${st.cw} px)`);
      await E(`window.__app.setPartTab(0, 'sound'); true`); await c.sleep(250);
      const cols = JSON.parse(await E(`JSON.stringify([...window.__app.cols[0].body.querySelectorAll('.fcolumn')].map((x) => [...x.querySelectorAll(':scope > .fsec2, :scope > .frow > .fsec2')].map((s) => s.getAttribute('aria-label')).join()))`));
      ok(cols.join(" | ") === "SOURCES | ROUTING,STEREO,MIXER | FILTERS · DIRT | FX,COMMON | MOD", `SOUND: SOURCES | ROUTING and STEREO over MIXER | FILTERS · DIRT | FX over COMMON, MOD below (owner 2026-11-24) (${cols.join(" | ")})`);
      const more = JSON.parse(await E(`(async () => { window.__app.setPartTab(0, 'more'); await new Promise((x) => setTimeout(x, 200)); const b = window.__app.cols[0].body; const r = { arp: !!b.querySelector('.fpage.arp .card'), matrix: b.querySelectorAll('.card.matrix').length, roll: !!b.querySelector('.rolltab, .tabbody.more') }; window.__app.setPartTab(0, 'sound'); await new Promise((x) => setTimeout(x, 200)); return JSON.stringify(r); })()`));
      ok(more.arp && more.matrix === 0 && more.roll, `ARP · SEQUENCE: the ARP and the roll on one tab, the MATRIX on its own (${JSON.stringify(more)})`);
      // the labels are in normal case on this page (owner 2026-11-24); compared in capitals
      const strip = (cs) => cs.map((x) => ({ ...x, labs: x.labs.map((l) => l.replace(/^\d/, "").toUpperCase()) }));
      const box = async () => strip(await cardsOf("sound"));
      const mixer = async () => JSON.parse(await E(`JSON.stringify((() => { const g = window.__app.cols[0].body.querySelector('.mxgrid'); const col = (n) => [...g.querySelectorAll('.cell')].filter((c) => !c.hidden && c.offsetParent && c.style.gridColumnStart === String(n)).map((c) => c.querySelector('.lab').textContent.replace(/^\\d/, '').toUpperCase()).join(); return { names: [...g.querySelectorAll('.mxname')].map((x) => x.textContent).join(), cols: [1, 2, 3, 4, 5, 6, 7, 8, 9].map(col) }; })())`));
      let b = await box(), mx = await mixer();
      ok(mx.names === "OSC 1,OSC 2,SUB OSC,NOISE,RING,DIRT A,DIRT B,MULTI FILTER,TWIN FILTER" && mx.cols.slice(0, 5).every((x) => x === "LEVEL,PAN,BUS") && mx.cols[5] === "" && mx.cols[6] === "" && mx.cols[7] === "PAN" && mx.cols[8] === "" && labs(b, "") === "STEREO WIDTH,BASS MONO",
        `MIXER: a strip each source (LEVEL, PAN, BUS), DIRT A / B empty while OFF, MULTI FILTER's PAN (TWIN FILTER's hides with its TYPE OFF); STEREO WIDTH and BASS MONO in their STEREO box (owner 2026-11-24: never under the filters) (stereo ${labs(b, "")}) (${mx.cols.join(" | ")})`);
      ok(labs(b, "SUB OSC") === "WAVE,OCTAVE" && labs(b, "NOISE") === "TYPE" && labs(b, "RING") === undefined,
        `SUB OSC, NOISE: their own controls, LEVEL and PAN in the MIXER; no RING box (owner 2026-11-24) (${["SUB OSC", "NOISE", "RING"].map((t) => t + " " + labs(b, t)).join(" | ")})`);
      ok(labs(b, "OSC 1") === "MODEL,COARSE,FINE", `OSC 1: MODEL (its own controls when it has them), COARSE, FINE (${labs(b, "OSC 1")})`);
      ok(/^RISE,FALL,CURVE,MODE,SYNC,/.test(labs(b, "CYCLE ENV") ?? ""), `CYCLE ENV: RISE FALL CURVE MODE, then SYNC and where it goes (${labs(b, "CYCLE ENV")})`);
      ok(labs(b, "TWIN FILTER") === "TYPE", `FILTERS / TWIN TYPE OFF: TWIN FILTER with TYPE alone (${labs(b, "TWIN FILTER")})`);
      ok(labs(b, "MULTI FILTER") === "MODE,SLOPE,CUTOFF,RESONANCE,KEY TRACK,FILTER ENV DEPTH,LFO 1 DEPTH,LFO 2 DEPTH", `MULTI FILTER: its kind, its frequency, what moves it (${labs(b, "MULTI FILTER")})`);
      ok(labs(b, "DIRT A") === "TYPE" && labs(b, "DIRT B") === "TYPE", `DIRT: DIRT A and DIRT B show TYPE alone while OFF (${labs(b, "DIRT A")} | ${labs(b, "DIRT B")})`);
      await U(`u.writeParam(0, 43, 1); u.writeX(0, 54, 1)`); b = await box(); mx = await mixer();
      ok(labs(b, "TWIN FILTER") === "TYPE,LINK,OFFSET,RESONANCE,KEY TRACK,FILTER ENV DEPTH,LFO 1 DEPTH,LFO 2 DEPTH" && labs(b, "DIRT A") === "TYPE,DRIVE" && mx.cols[5] === "LEVEL,PAN",
         `FILTERS / TYPE LP, DIRT A SOFT: TWIN FILTER, DIRT A (TYPE, DRIVE; LEVEL and PAN in the MIXER) (${labs(b, "TWIN FILTER")} | ${labs(b, "DIRT A")} | ${mx.cols[5]})`);
      ok(labs(b, "ROUTING") === "ROUTING,BLEND,ANALOG DRIFT,ANALOG WARMTH", `ROUTING / TYPE LP: ROUTING, BLEND, ANALOG DRIFT and ANALOG WARMTH in one row under the diagram (owner 2026-11-26) (${labs(b, "ROUTING")})`);
      const pans = JSON.parse(await E(`JSON.stringify([...window.__app.cols[0].body.querySelectorAll('.cell.pan .lab')].map((l) => l.textContent.replace(/^\\d/, '').toUpperCase()))`));
      ok(pans.length >= 8 && pans.every((x) => /PAN$/.test(x)) && !pans.includes("OSC 1 PAN"), `PAN: every PAN marked, not the modulation amounts that move a PAN (owner 2026-11-23) (${pans.join(", ")})`);
      const pv = JSON.parse(await E(`JSON.stringify([...window.__app.cols[0].body.querySelectorAll('.mxgrid .cell.pan .val')].map((v) => v.textContent))`));
      ok(pv.length >= 5 && pv.every((x) => /^(>C<|[LR]\d+)$/.test(x)), `PAN: the value reads L23 / R52, the centre >C< (owner 2026-11-24) (${pv.join(" ")})`);
      const lay = async () => E(`[...window.__app.cols[0].body.querySelectorAll('.fsec2[aria-label=ROUTING] .fpic svg text')].map((t) => t.textContent).join(' ')`);
      const l0 = await lay(); await U(`u.writeX(0, 0, 3)`); const l3 = await lay(); await U(`u.writeX(0, 0, 0)`);
      ok(/MULTI FILTER/.test(l0) && /DIRT A/.test(l0) && l0 !== l3, `ROUTING: the picture draws the chosen LAYOUT and changes with it (${l0} / ${l3})`);
      await U(`u.writeX(0, 54, 5)`); b = await box();
      ok(labs(b, "DIRT A") === "TYPE,BITS", `DIRT: on CRUSH DIRT A's DRIVE reads BITS (${labs(b, "DIRT A")})`);
      await U(`u.writeX(0, 54, 0); u.writeX(0, 57, 1)`); b = await box(); mx = await mixer();
      ok(labs(b, "DIRT B") === "TYPE,DRIVE" && mx.cols[6] === "LEVEL,PAN", `DIRT: DIRT B (TYPE, DRIVE; LEVEL and PAN in the MIXER) (${labs(b, "DIRT B")} | ${mx.cols[6]})`);
      await U(`u.writeX(0, 57, 0)`);
      await U(`u.writeX(0, 1, 0)`); b = await box();
      ok(labs(b, "TWIN FILTER") === "TYPE,LINK,CUTOFF,RESONANCE,KEY TRACK,FILTER ENV DEPTH,LFO 1 DEPTH,LFO 2 DEPTH", `FILTERS: LINK off renames OFFSET to CUTOFF and hides nothing (${labs(b, "TWIN FILTER")})`);
      await U(`u.writeX(0, 1, 1)`);
      const opts = JSON.parse(await E(`JSON.stringify([...[...window.__app.cols[0].body.querySelectorAll('.card')].find((x) => x.querySelector('h3 .ttl')?.textContent === 'TWIN FILTER').querySelectorAll('select option')].filter((o) => !o.hidden && !o.disabled).map((o) => o.textContent))`));
      ok(opts.join() === "OFF,LOW-PASS,BAND-PASS,HIGH-PASS,NOTCH,LADDER,COMB", `TYPE list: ${opts.join(" ")}`);
      await U(`u.writeParam(0, 43, 6)`); b = await box();
      ok(labs(b, "TWIN FILTER") === "TYPE,TUNE,FEEDBACK,FILTER ENV DEPTH,LFO 1 DEPTH,LFO 2 DEPTH", `FILTERS / COMB: LINK and KEY TRACK are not drawn, the cutoff reads TUNE and the resonance FEEDBACK (${labs(b, "TWIN FILTER")})`);
      const tip = await E(`[...window.__app.cols[0].body.querySelectorAll('.card h3 .ttl')].find((x) => x.textContent === 'TWIN FILTER').title`);
      ok(/LINK: the comb follows the played note by itself/.test(tip), "FILTERS: the card's tooltip says why LINK is not drawn (COMB)");
      await U(`u.writeParam(0, 43, 0)`);
      const osc = `[...window.__app.cols[0].body.querySelectorAll('.card')].find((x) => x.querySelector('h3 .ttl')?.textContent === 'OSC 1').querySelector('.fpic svg').innerHTML`;
      const w0 = await E(osc); await U(`u.writeX(0, 28, 3)`); await c.sleep(300); const w1 = await E(osc); await U(`u.writeX(0, 28, 0)`);
      ok(w0 && w1 && w0 !== w1, "pictures: OSC 1's wave is drawn again when its MODEL changes");
      ok((await E(`window.__app.cols[0].body.querySelectorAll('.ffield').length`)) === 0, "SOUND: no stereo field picture (the MIXER replaces it, owner 2026-11-24)");
    }
    // the matrix: CYCLE as a source, the new destinations by the firmware's names, offered by the TWIN TYPE
    await U(`u.writeParam(0, 43, 1)`); await E(`window.__app.setPartTab(0, 'matrix'); true`); await c.sleep(300);
    const mt = JSON.parse(await E(`JSON.stringify((() => { const r = window.__app.cols[0].body.querySelector('.mrow:not(.mhead)'); const sel = r.querySelectorAll('select'); const txt = (s) => [...s.options].filter((o) => !o.hidden && !o.disabled).map((o) => o.textContent);
      return { src: txt(sel[0]), dst: txt(sel[1]) }; })())`));
    ok(mt.src.includes("CYCLE") && ["TWIN CUTOFF", "TWIN RES", "DIRT A DRIVE", "ROUTING BLEND", "SUB OSC LEVEL"].every((x) => mt.dst.includes(x)), `MATRIX: the source CYCLE and the destinations TWIN CUTOFF, TWIN RES, DIRT A DRIVE (L/RRY's FILTER DRIVE), ROUTING BLEND, SUB OSC LEVEL are (names since 2026-11-24) in the lists (TYPE LP)`);
    await U(`u.writeParam(0, 43, 0)`); await c.sleep(200);
    const mt2 = JSON.parse(await E(`JSON.stringify((() => { const sel = window.__app.cols[0].body.querySelector('.mrow:not(.mhead)').querySelectorAll('select'); return [...sel[1].options].filter((o) => !o.hidden && !o.disabled).map((o) => o.textContent); })())`));
    ok(!mt2.some((x) => ["TWIN CUTOFF", "TWIN RES", "DIRT A DRIVE", "ROUTING BLEND"].includes(x)) && mt2.includes("SUB OSC LEVEL"), "MATRIX: with TYPE OFF the TWIN destinations are not offered (SUB OSC LEVEL is)");
    // the unit follows: a slot turned on the unit shows in its card
    await E(`window.__app.setPartTab(0, 'snr'); true`); await c.sleep(200);
    await E(`window.__app.mock.deviceTurnX(0, 6, 90); true`); await c.sleep(300);
    ok((await E(`window.__app.cols[0].body.querySelector('.mxgrid .cell[title^="LEVEL: Volume of the sub"] .val').textContent`)) !== "0", "SUB OSC: a LEVEL turned on the unit shows in the MIXER card (the CHANGED push, scope 2)");
    {   // a control of an extension slot writes through scope 2, UNDO puts the value back, the card's reset button writes the defaults
      const lvl = `[...window.__app.cols[0].body.querySelectorAll('.card')].find((x) => x.querySelector('h3 .ttl')?.textContent === 'SUB OSC')`;
      await E(`window.__app.mock.parts[0].x[6] = 0; window.__app.unit.parts[0].x[6] = 0; window.__app.refresh(); true`); await c.sleep(150);
      await E(`(() => { const i = window.__app.cols[0].body.querySelector('.mxgrid .cell[title^="LEVEL: Volume of the sub"] input'); i.value = 80; i.dispatchEvent(new Event('input', { bubbles: true })); return true; })()`);
      await E(`window.__app.unit.idle().then(() => true)`);
      ok((await E(`window.__app.mock.parts[0].x[6]`)) === 80, "SUB OSC: moving LEVEL writes extension slot 6 of the unit (scope 2)");
      await E(`window.__app.doUndo(0).then(() => window.__app.unit.idle()).then(() => true)`); await c.sleep(150);
      ok((await E(`window.__app.mock.parts[0].x[6]`)) === 0, "SUB OSC: UNDO puts the old LEVEL back on the unit");
      await E(`window.__app.mock.parts[0].x[7] = 0; window.__app.mock.parts[0].x[9] = 50; window.__app.unit.readPart(0).then(() => true)`); await c.sleep(200);
      await E(`${lvl}.querySelector('.rst').click(); true`); await c.sleep(400);
      await E(`window.__app.unit.idle().then(() => true)`);
      ok((await E(`JSON.stringify(window.__app.mock.parts[0].x.slice(6, 10))`)) === "[0,1,0,50]", "SUB OSC: the card's reset writes the defaults (WAVE SINE, OCTAVE -1, LEVEL 0); SUB BAL (slot 9, ROUTING's) is not touched");
    }
    ok((await E(`window.__app.say ? true : false`)) && JSON.stringify(await c.errors?.()).indexOf("exception") < 0, "FILTERS: no script error while the pages were built");
  }
  // the checks themselves: they must catch what they are for
  await E(`window.__app.setPartTab(0, 'osc1'); (() => { const st = document.createElement('style'); st.id = 'selftest'; st.textContent = '.grid, .fgrid, .fseg { gap: 0 !important } .fgrid > .cell, .fseg > .cell { padding: 0 !important; border: 0 !important } .seg { min-width: min-content !important; flex: 1 1 auto !important } .gpage .fseg > .cell { flex: 0 0 30px !important; width: 30px !important }'; document.head.append(st); return true; })()`);
  await c.sleep(300);
  ok(JSON.parse(await E(CHECK)).length > 0, "spacing: the check finds controls that touch (self-test with the gaps removed)");
  await E(`(() => { document.getElementById('selftest').textContent = '.gpage .fseg > .cell > .top > .right { position: absolute !important; grid-row: 3 !important; left: 50% !important; top: 50% !important; transform: translate(-50%, -50%) }'; return true; })()`);
  await c.sleep(300);
  ok(JSON.parse(await E(CHECK)).some((x) => / value on its bar/.test(x)), "spacing: the check finds a value drawn on its bar (self-test on the SOUND page)");
  await E(`(() => { document.getElementById('selftest').textContent = '.cell .slider { height: 90px !important }'; return true; })()`);
  await c.sleep(300);
  ok(JSON.parse(await E(FIT)).some((x) => / needs \d+ px, has /.test(x)), "overflow: the check finds a tab that would scroll (self-test with tall sliders)");
  await c.close(); server.close();
}

// ---- the editor2 round (owner 2026-10-21): the MIXER under its title line (A4), the PATCH box order (A5), every box full width, the tab strip.
// Headless Chrome, ANALOG (L/RRY's voice), the three sizes; the report lines are printed, the checks fail the run
async function structure() {
  const { launch, CHROME } = await import("./cdp.mjs");
  if (!CHROME) { console.log("structure: no Chrome found   skip"); return; }
  const http = await import("node:http"), { readFile } = await import("node:fs/promises"), { extname, normalize } = await import("node:path");
  const MIME = { ".js": "text/javascript", ".json": "application/json", ".html": "text/html", ".css": "text/css", ".png": "image/png", ".svg": "image/svg+xml" };
  const server = http.createServer(async (req, res) => { try { let p = decodeURIComponent(new URL(req.url, "http://x").pathname); if (p.endsWith("/")) p += "index.html"; const f = normalize(join(HERE, p)); if (!f.startsWith(HERE)) throw 0; const b = await readFile(f); res.writeHead(200, { "content-type": MIME[extname(f)] || "application/octet-stream" }); res.end(b); } catch { res.writeHead(404); res.end(); } });
  await new Promise((r) => server.listen(0, "127.0.0.1", r));
  // in the page: for every titled card / block of the visible columns: no control above the bottom edge of the title box; the box as wide as its area; the control cells as wide as everyone's
  const CHECK = `(() => {
    const out = { under: [], wide: [], cell: [], checked: [] }, vis = (e) => e.offsetParent && e.getBoundingClientRect().width > 0;
    for (const body of document.querySelectorAll('.colbody')) {
      if (!vis(body)) continue;
      const tab = body.dataset.tab, nm = (body.closest('.col.glob') ? 'GLOBAL ' : 'PART ') + tab, widths = [];
      for (const sec of body.querySelectorAll('section.card, section.block')) {
        if (!vis(sec) ) continue;
        const ttl = sec.querySelector(':scope > h3 .ttl'), r = sec.getBoundingClientRect();
        if (ttl) {
          out.checked.push(nm + ': ' + ttl.textContent);
          const bottom = ttl.getBoundingClientRect().bottom;
          for (const el of sec.querySelectorAll('.cell, .mrow, .grid, .hgrid, .flow, select, input, .seg')) {
            if (!vis(el) || el.closest('h3')) continue;
            if (el.getBoundingClientRect().top < bottom - 0.5) out.under.push(nm + ': ' + ttl.textContent + ' / ' + (el.className || el.tagName) + ' ' + (el.querySelector?.('.lab')?.textContent ?? ''));
          }
        }
        const par = sec.parentElement;
        if (par && par.matches('.tabbody, .gbody')) { const pc = par.getBoundingClientRect(), ps = getComputedStyle(par); const room = pc.width - parseFloat(ps.paddingLeft) - parseFloat(ps.paddingRight); if (Math.abs(r.width - room) > 1.5) out.wide.push(nm + ': ' + (ttl?.textContent ?? sec.className) + ' ' + Math.round(r.width) + ' of ' + Math.round(room)); }
        if (!sec.classList.contains('five') && !sec.classList.contains('matrix')) for (const cell of sec.querySelectorAll(':scope > .grid > .cell')) if (vis(cell)) widths.push(Math.round(cell.getBoundingClientRect().width));
      }
      if (widths.length && Math.max(...widths) - Math.min(...widths) > 2) out.cell.push(nm + ': control cells ' + Math.min(...widths) + ' .. ' + Math.max(...widths) + ' px');
    }
    return JSON.stringify(out);
  })()`;
  const SIZES = [[1920, 940, "1920 x 1080"], [1440, 780, "1440 x 900"], [1280, 600, "1280 x 720"]];
  for (const [W, H, screen] of SIZES) {
    const c = await launch(); const E = (x) => c.eval(x);
    await c.open(`http://127.0.0.1:${server.address().port}/editor/?mock=1`, W, H);
    await c.until("window.__app && window.__app.unit && window.__app.mock"); await c.sleep(500);
      const under = new Set(), wide = new Set(), cell = new Set(), checked = new Set();
    for (const n of ["L/RRY"]) {
      for (const tab of ["osc1", "osc2", "snr", "filters", "routing", "dirt", "sends", "chorus", "delay", "reverb", "ampenv", "filterenv", "cycle", "lfo1", "lfo2", "lfodest", "matrix", "common", "arp"]) {
        await E(`window.__app.setPartTab(0, null, '${tab}'); true`); await c.sleep(300);
        const r = JSON.parse(await E(CHECK)); r.under.forEach((x) => under.add(n + ' ' + x)); r.wide.forEach((x) => wide.add(n + ' ' + x)); r.cell.forEach((x) => cell.add(n + ' ' + x)); r.checked.forEach((x) => checked.add(x));
      }
    }
    // the GLOBAL column
    const exc = new Set();
    for (const g of ["midi", "settings"]) {
      await E(`window.__app.setGlobalTab('${g}', true); true`); await c.sleep(500); const r = JSON.parse(await E(CHECK)); r.under.forEach((x) => under.add(x)); r.checked.forEach((x) => checked.add(x));
      if (W >= 1500) { r.wide.forEach((x) => wide.add(x)); r.cell.forEach((x) => cell.add(x)); } else r.wide.forEach((x) => exc.add(x));   // (below 1500 px the GLOBAL view shows two cards to a line: Q4)
    }
    if (exc.size) console.log(`  full width ${screen}: the GLOBAL view shows two cards to a line, exceptions (${exc.size}): ${[...exc].slice(0, 4).join("; ")} ...`);
    await E(`window.__app.setView('parts'); true`);
    ok(under.size === 0, `title line ${screen}: no control above the bottom edge of its card's title box (${checked.size} titled cards and blocks checked)${under.size ? "\n    " + [...under].slice(0, 10).join("\n    ") : ""}`);
    ok(wide.size === 0, `full width ${screen}: every card and block has the width of its area${wide.size ? "\n    " + [...wide].slice(0, 10).join("\n    ") : ""}`);
    ok(cell.size === 0, `control width ${screen}: every control cell of a tab is as wide as everyone's${cell.size ? "\n    " + [...cell].slice(0, 10).join("\n    ") : ""}`);
    if (screen === SIZES[0][2]) console.log("  cards checked for the title line: " + [...checked].join(" | "));
    // the PATCH box: the current patch, Browse... Init..., PATCH LEVEL, PAN (owner 2026-11-23: no MIXER block, PAN here)
    const ord = JSON.parse(await E(`JSON.stringify([...document.querySelector('.col.part .patchblock .hgrid').children].map((x) => x.classList.contains('btncell') ? [...x.querySelectorAll('button')].map((b) => b.textContent).join('+') : x.querySelector('.lab')?.textContent))`));
    ok(ord.join() === ",Browse...+Init...,PATCH LEVEL,PAN,MORPH", `PATCH box ${screen}: the current patch (arrows, number, name), Browse... Init..., PATCH LEVEL, PAN, MORPH (owner 2026-11-24) (${ord.join(" | ")})`);
    // the tab strip: the five tabs on one line (owner 2026-11-24)
    const st = JSON.parse(await E(`JSON.stringify([...document.querySelectorAll('.col.part .tabs')].map((s) => ({ sw: s.scrollWidth, cw: s.clientWidth, words: [...s.querySelectorAll('[role=tab]')].map((t) => t.textContent), w: [...s.querySelectorAll('[role=tab]')].map((t) => Math.round(t.getBoundingClientRect().width)) })))`));
    ok(st.every((x) => x.sw <= x.cw && x.words.join() === "SOUND,MATRIX,ARP · SEQUENCE,PATCHES,SETTINGS"), `tab strip ${screen}: ${st[0].words.length} tabs on one line, SOUND MATRIX ARP · SEQUENCE PATCHES SETTINGS (strip ${st[0].sw} of ${st[0].cw} px; ${st[0].words.map((t, i) => t + " " + st[0].w[i]).join(", ")})`);
    await c.close();
  }
  server.close();
}

// ---- the lists (editor2 items 7 and 12, A8): PATTERNS is one list (32 rows, what the unit reports), no part chooser, no "empty", no kind words, no Clear;
// the PATTERNS save buttons name what they replace and nothing is written before the dialog is confirmed (BUG_SAVE_FORM.md, adapted: these lists have no selected row and no
// preset slot, each row has its own buttons and a confirmation)
async function lists() {
  const { launch, CHROME } = await import("./cdp.mjs");
  if (!CHROME) { console.log("lists: no Chrome found   skip"); return; }
  const http = await import("node:http"), { readFile } = await import("node:fs/promises"), { extname, normalize } = await import("node:path");
  const MIME = { ".js": "text/javascript", ".json": "application/json", ".html": "text/html", ".css": "text/css", ".png": "image/png", ".svg": "image/svg+xml" };
  const server = http.createServer(async (req, res) => { try { let p = decodeURIComponent(new URL(req.url, "http://x").pathname); if (p.endsWith("/")) p += "index.html"; const f = normalize(join(HERE, p)); if (!f.startsWith(HERE)) throw 0; const b = await readFile(f); res.writeHead(200, { "content-type": MIME[extname(f)] || "application/octet-stream" }); res.end(b); } catch { res.writeHead(404); res.end(); } });
  await new Promise((r) => server.listen(0, "127.0.0.1", r));
  for (const mode of ["pat32", "1"]) {
    const c = await launch(), E = (x) => c.eval(x);
    await c.open(`http://127.0.0.1:${server.address().port}/editor/?mock=${mode}`, 1920, 940);
    await c.until("window.__app && window.__app.unit && window.__app.mock"); await c.sleep(500);
    await E(`window.__app.setGlobalTab('patterns', true); true`); await c.sleep(2500);
    const rows = JSON.parse(await E(`JSON.stringify([...document.querySelectorAll('.col.glob .mrow2')].map((r) => ({ t: r.textContent, ti: r.title + ' ' + [...r.querySelectorAll('button')].map((b) => b.title).join(' '), b: [...r.querySelectorAll('button')].map((b) => b.textContent) })))`));
    const want = 32;
    ok(rows.length === want, `PATTERNS (?mock=${mode}): ${rows.length} rows, one list for the whole device (want ${want})`);
    ok(!(await E(`!!document.querySelector('.col.glob .patwrap select')`)) && !rows.some((r) => /empty|saved/i.test(r.t + r.ti)) && !rows.some((r) => r.b.includes("Clear...")), `PATTERNS (?mock=${mode}): no part chooser, no "empty" or "saved" in a row or tooltip, no Clear button`);
    ok(rows.every((r, i) => r.b[1].startsWith(`Replace P${String(i + 1).padStart(2, "0")} `) && r.b[0] === "Recall"), `PATTERNS (?mock=${mode}): every slot holds a pattern; its save button reads Replace P01 NAME ... (${rows[6].b[1]})`);
    // nothing is written before the dialog is confirmed; Cancel leaves the unit as it was
    const row = 6, label = `P${String(row + 1).padStart(2, "0")}`;
    const press = (n) => E(`(() => { const r = document.querySelectorAll('.col.glob .mrow2')[${row}]; [...r.querySelectorAll('button')].find((b) => /^(Replace|Save)/.test(b.textContent)).click(); return true; })()`);
    const w0 = await E(`window.__app.mock.log.filter((x) => /^write 2[1-3]/.test(x)).length`);
    await press(); await c.sleep(300);
    const dlg = await E(`document.querySelector('dialog.ask h2')?.textContent`);
    ok(new RegExp(`^Save the pattern to ${label}$`).test(dlg ?? ""), `PATTERNS (?mock=${mode}): the save button of ${label} opens its own dialog: "${dlg}"`);
    await E(`[...document.querySelectorAll('dialog.ask button')].find((b) => b.textContent === 'Cancel').click(); true`); await c.sleep(500);
    ok((await E(`window.__app.mock.log.filter((x) => /^write 2[1-3]/.test(x)).length`)) === w0 && !(await E(`!!document.querySelector('dialog.ask')`)), `PATTERNS (?mock=${mode}): Cancel writes nothing`);
    await press(); await c.sleep(300);
    await E(`[...document.querySelectorAll('dialog.ask button')].find((b) => b.textContent === 'Save').click(); true`); await c.sleep(2500);
    ok((await E(`window.__app.mock.log.filter((x) => /^write 2[1-3]/.test(x)).length`)) === w0 + 1, `PATTERNS (?mock=${mode}): confirmed, exactly one object is written`);
    await c.close();
  }
  server.close();
}

// ---- item 11b (task 9): linked controls on both tabs. The depths of the FILTER ENV and the LFOs on the cutoffs are on the FX tab's unit pages and on the source's own tab (ENV / LFO): one stored value
// (same parameter id in app.js: P_E2FLT, P_LD_FLT, X_LFO2), so a change made on one tab is what the other shows
async function linked() {
  const { launch, CHROME } = await import("./cdp.mjs");
  if (!CHROME) { console.log("linked: no Chrome found   skip"); return; }
  const http = await import("node:http"), { readFile } = await import("node:fs/promises"), { extname, normalize } = await import("node:path");
  const MIME = { ".js": "text/javascript", ".json": "application/json", ".html": "text/html", ".css": "text/css", ".png": "image/png", ".svg": "image/svg+xml" };
  const server = http.createServer(async (req, res) => { try { let p = decodeURIComponent(new URL(req.url, "http://x").pathname); if (p.endsWith("/")) p += "index.html"; const f = normalize(join(HERE, p)); if (!f.startsWith(HERE)) throw 0; const b = await readFile(f); res.writeHead(200, { "content-type": MIME[extname(f)] || "application/octet-stream" }); res.end(b); } catch { res.writeHead(404); res.end(); } });
  await new Promise((r) => server.listen(0, "127.0.0.1", r));
  const c = await launch(), E = (x) => c.eval(x);
  await c.open(`http://127.0.0.1:${server.address().port}/editor/?mock=1`, 1920, 940);
  await c.until("window.__app && window.__app.unit && window.__app.mock"); await c.sleep(500);
  // a cell's text on a tab: the card with this title, the control with this label -> its value text, or null when it is not drawn
  const val = async (tab, card, label) => { await E(`window.__app.setPartTab(0, null, '${tab}'); true`); await c.sleep(250); return E(`(() => { const s = [...window.__app.cols[0].body.querySelectorAll('section.card')].find((x) => !x.hidden && x.querySelector('h3 .ttl')?.textContent === '${card}'); const cl = s && [...s.querySelectorAll('.cell')].find((x) => !x.hidden && !x.classList.contains('gone') && x.querySelector('.lab')?.textContent.replace(/^\\d/, '').toUpperCase() === '${label}'); return cl ? cl.querySelector('.right')?.textContent ?? '' : null; })()`); };
  // move the cell's slider the way a hand does (input + change)
  const move = async (tab, card, label, to) => { await E(`window.__app.setPartTab(0, null, '${tab}'); true`); await c.sleep(250); await E(`(() => { const s = [...window.__app.cols[0].body.querySelectorAll('section.card')].find((x) => x.querySelector('h3 .ttl')?.textContent === '${card}'); const cl = [...s.querySelectorAll('.cell')].find((x) => x.querySelector('.lab')?.textContent.replace(/^\\d/, '').toUpperCase() === '${label}'); const i = cl.querySelector('input[type=range]'); const lo = +i.min, hi = +i.max; i.value = String(Math.round(lo + (hi - lo) * ${to})); i.dispatchEvent(new Event('input', { bubbles: true })); i.dispatchEvent(new Event('change', { bubbles: true })); return true; })()`); await c.sleep(300); };
  // 2026-11-23 (the Force arrangement): a cutoff depth has one place, the filter's own card on FILTERS (as on the Force), and moving it there writes the unit
  const ONE = [["MULTI FILTER", "FILTER ENV DEPTH", 114], ["MULTI FILTER", "LFO 1 DEPTH", 14], ["TWIN FILTER", "LFO 2 DEPTH", 133]];
  await E(`(window.__app.unit.writeParam(0, 43, 1), window.__app.unit.idle()).then(() => true)`);
  for (const [card, label, id] of ONE) {
    const v0 = await val("sound", card, label);
    await move("sound", card, label, 0.8);
    const v1 = await val("sound", card, label);
    const elsewhere = JSON.parse(await E(`JSON.stringify([...window.__app.cols[0].body.querySelectorAll('.cell:not(.gone)')].filter((cl) => cl.querySelector('.lab')?.textContent.replace(/^\\d/, '').toUpperCase() === '${label}').map((cl) => cl.closest('section.card')?.querySelector('h3 .ttl')?.textContent ?? '?').filter((t) => t !== 'MULTI FILTER' && t !== 'TWIN FILTER'))`));
    ok(v0 != null && v1 != null && v1 !== v0 && elsewhere.length === 0, `one place: ${card} ${label} is in its filter's box only and moving it changes it (${v0} > ${v1}; elsewhere: ${elsewhere.join(" ") || "none"})`);
  }
  await c.close(); server.close();
}
