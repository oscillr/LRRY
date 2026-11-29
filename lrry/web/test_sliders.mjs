// SPDX-License-Identifier: GPL-3.0-only
// 0.2.24 (owner: the ENV 2 / LFO 1 / LFO 2 -> CUTOFF depth sliders of MULTI FILTER 2/2 could not be dragged). Headless Chrome drives /editor/?mock=1 and DRAGS EVERY
// slider of the editor with real mouse events: every tab of the part and of the global column, every visible <input type=range> (the relabelled depth cards included). A drag
// must land near its target (a control rebuilt mid-drag loses the pointer after the first move) and the simulated unit must receive exactly that parameter. Also: a bipolar
// slider (PAN, a depth, WIDTH) draws its fill from its zero point, a plain one from the left. Skipped (exit 0) when no Chrome is installed (CHROME=/path overrides).
//   node web/test_sliders.mjs      (use the emsdk node)
import http from "node:http";
import { readFile } from "node:fs/promises";
import { extname, join, normalize } from "node:path";
import { fileURLToPath } from "node:url";
import { launch, CHROME } from "./cdp.mjs";

if (!CHROME) { console.log("no Chrome found: slider test skipped"); process.exit(0); }
let fails = 0;
const ok = (c, what) => { console.log(`${what.padEnd(112)} ${c ? "ok" : "FAIL"}`); if (!c) fails++; };
const ROOT = fileURLToPath(new URL(".", import.meta.url));
const MIME = { ".js": "text/javascript", ".mjs": "text/javascript", ".json": "application/json", ".html": "text/html", ".css": "text/css", ".png": "image/png", ".svg": "image/svg+xml", ".ttf": "font/ttf", ".wav": "audio/wav" };
const server = http.createServer(async (req, res) => {
  try { let p = decodeURIComponent(new URL(req.url, "http://x").pathname); if (p.endsWith("/")) p += "index.html"; const f = normalize(join(ROOT, p)); if (!f.startsWith(ROOT)) throw new Error("outside");
    const b = await readFile(f); res.writeHead(200, { "content-type": MIME[extname(f)] || "application/octet-stream" }); res.end(b); } catch { res.writeHead(404); res.end("not found"); }
});
await new Promise((r) => server.listen(0, "127.0.0.1", r));
const c = await launch();
const E = (x) => c.eval(x);
const idle = () => E("(async () => { await window.__app.unit.idle(); return true; })()");
const snap = () => E("JSON.stringify({ p: window.__app.mock.parts.map((q) => q.p), x: window.__app.mock.parts.map((q) => q.x), g: window.__app.mock.g, m: window.__app.mock.menu.map((x) => x[6]), f: window.__app.mock.fader, l: JSON.stringify(window.__app.mock.motion) })").then(JSON.parse);   // (2026-11-27: the MORPH fader and the PARAMETER LOCKS too: their sliders write those)
const changed = (a, b) => {
  const out = [];
  for (let k = 0; k < a.p.length; k++) a.p[k].forEach((v, i) => { if (v !== b.p[k][i]) out.push(`part ${k + 1} id ${i}`); });
  for (let k = 0; k < a.x.length; k++) a.x[k].forEach((v, i) => { if (v !== b.x[k][i]) out.push(`part ${k + 1} extension slot ${i}`); });   // (cloud job I: SUB OSC, CYCLE ENV and the TWIN cards' slots)
  a.g.forEach((v, i) => { if (v !== b.g[i]) out.push(`global ${i}`); });
  a.m.forEach((v, i) => { if (v !== b.m[i]) out.push(`menu ${i}`); });
  if (a.f !== b.f) out.push("the MORPH fader");
  if (a.l !== b.l) out.push("a parameter lock");
  return out;
};
// the visible sliders of column col (0 part 1, 2 the global one): their label, value, range and the thumb's track in page coordinates
const sliders = (col) => E(`JSON.stringify((() => {
  const column = document.querySelectorAll('.col')[${col}], out = [];
  for (const el of column.querySelectorAll('.cell input[type=range]')) {
    const cell = el.closest('.cell');
    if (!el.offsetParent || cell.classList.contains('gone') || el.disabled) continue;
    const r = el.getBoundingClientRect(), lab = cell.querySelector('.lab')?.textContent || '?', card = cell.closest('section')?.querySelector('h3')?.firstChild?.textContent?.trim() || '';
    const fill = cell.querySelector('.fill'), bip = !!cell.querySelector('.slider.bipolar');
    out.push({ lab, card, min: +el.min, max: +el.max, v: +el.value, x0: r.left + 6, x1: r.right - 6, y: r.top + r.height / 2, bip, knob: !!el.closest('.gpage'), view: el.getAttribute('aria-label') === 'STEP' && !!el.closest('.lockscard'), fill: fill ? { left: fill.style.left, width: fill.style.width } : null });
  }
  return out;
})())`).then(JSON.parse);
const tabsOf = (col) => E(`JSON.stringify([...document.querySelectorAll('.col')[${col}].querySelectorAll('.tab')].map((b) => b.textContent))`).then(JSON.parse);
const clickTab = (col, name) => E(`(() => { const b = [...document.querySelectorAll('.col')[${col}].querySelectorAll('.tab')].find((x) => x.textContent === ${JSON.stringify(name)}); b.click(); return !!b; })()`);

await c.open(`http://127.0.0.1:${server.address().port}/editor/?mock=1`, 1920, 1080);
await c.until("!!window.__app && !!window.__app.unit && !!window.__app.mock", 15000);
await idle();
await E("(async () => { window.__app.unit.writeParam(0, 43, 1); await window.__app.unit.idle(); return true; })()");   // (cloud job I: the second filter on (LP), so TWIN FILTER, TWIN CUTOFF MOD and TWIN CHAIN are drawn and their sliders dragged)
await idle(); await c.sleep(100);
let total = 0, dragged = 0, bipolarSeen = 0, plainSeen = 0;
const broken = [];
for (const col of [0, 1]) {   // (the part column, the global column)
  // (2026-11-23: the part column's tabs are the Force keys' tabs, opened by name; SEQUENCE, PATCHES and PATTERNS have no parameter sliders)
  const tabs = col === 0 ? ["osc1", "osc2", "snr", "filters", "routing", "dirt", "sends", "chorus", "delay", "reverb", "ampenv", "filterenv", "cycle", "lfo1", "lfo2", "lfodest", "matrix", "common", "arp"]
    : (await tabsOf(col)).filter((t) => !["PATCHES", "PATTERNS"].includes(t));
  for (const tab of tabs) {
    if (col === 0) await E(`window.__app.setPartTab(0, null, '${tab}'); true`); else await clickTab(col, tab);
    await idle(); await c.sleep(60);
    const list = await sliders(col);
    for (let si = 0; si < list.length; si++) {
      // 0.2.25: a column can be taller than the window (the GLOBAL tab with the MASTER cards): the slider is scrolled into view first, then measured again
      await E(`(() => { const all = [...document.querySelectorAll('.col')[${col}].querySelectorAll('.cell input[type=range]')].filter((el) => el.offsetParent && !el.closest('.cell').classList.contains('gone') && !el.disabled); all[${si}]?.scrollIntoView({ block: 'center' }); return true; })()`);
      await c.sleep(30);
      const s = (await sliders(col))[si] ?? list[si];
      if (s.max <= s.min) continue;
      total++;
      const span = s.max - s.min, width = s.x1 - s.x0;
      const tx = (v) => s.x0 + (v - s.min) / span * width;
      const target = s.v - s.min < span / 2 ? s.min + Math.round(span * 0.85) : s.min + Math.round(span * 0.15);   // the far side of the range: a long drag
      const before = await snap();
      if (s.knob) {   // (2026-11-27) on the columns page (.gpage) a slider is drawn as a knob (controls.js, 2026-11-24): turned by dragging right / up, the whole range over 160 px from where it is grabbed
        const xm = (s.x0 + s.x1) / 2;
        await c.drag(xm, s.y, xm + (target - s.v) / span * 160, s.y);
      } else await c.drag(tx(s.v), s.y, tx(target), s.y);
      await idle(); await c.sleep(40);
      const after = await snap(), diff = changed(before, after);
      const now = (await sliders(col)).filter((q) => q.lab === s.lab).sort((a, b) => Math.abs(a.x0 - s.x0) + Math.abs(a.y - s.y) - Math.abs(b.x0 - s.x0) - Math.abs(b.y - s.y))[0];   /* (by label, the nearest: a card's heading may appear after a late read, a body may be drawn again) */
      const landed = now && Math.abs(now.v - target) <= Math.max(2, span * 0.08);
      if (landed && (diff.length >= 1 || s.view)) dragged++;   // (2026-11-27: the PARAMETER LOCKS card's STEP picks the step shown and edited: it writes nothing to the unit by design)
      else broken.push(`${tab} / ${s.card} / ${s.lab}: value ${s.v} -> ${now ? now.v : "?"} (target ${target}), unit changed [${diff.join(", ")}]`);
      // the fill: from the left (plain) or from the zero point (bipolar), as drawn after the drag
      if (now && now.fill) {
        const left = parseFloat(now.fill.left), w = parseFloat(now.fill.width), zero = s.min < 0 && s.max > 0 ? 0 : null;
        const bal = /^\d?Bus$/i.test(s.lab);          // (2026-11-27) a BUS is the A / B balance: its middle is the even split, so it fills from the middle like every BUS, the SUB's 0..127 one too (owner 2026-11-23)
        if (now.bip !== (s.min < 0 && s.max > 0) && !(bal && now.bip)) broken.push(`${tab} / ${s.card} / ${s.lab}: range ${s.min}..${s.max} is drawn ${now.bip ? "from the centre" : "from the left"} (the centre fill is only for a range that goes below zero)`);
        if (now.bip) {
          bipolarSeen++;
          const z = zero ?? (bal ? (s.min + s.max) / 2 : 0), lo = Math.min(now.v, z), hi = Math.max(now.v, z);
          if (Math.abs(left - (lo - s.min) / span * 100) > 1.5 || Math.abs(w - (hi - lo) / span * 100) > 1.5) broken.push(`${tab} / ${s.card} / ${s.lab}: bipolar fill left ${left} width ${w} for value ${now.v} (zero ${z})`);
        } else {
          plainSeen++;
          if (Math.abs(left) > 0.5 || Math.abs(w - (now.v - s.min) / span * 100) > 1.5) broken.push(`${tab} / ${s.card} / ${s.lab}: fill left ${left} width ${w} for value ${now.v}`);
        }
      }
      // back to where it was (so the hide rules of the other cards stay as the mock starts)
      if (col === 0) {
        const i = before.p[0].findIndex((v, k) => v !== after.p[0][k]);
        if (i >= 0) await E(`(async () => { window.__app.unit.writeParam(0, ${i}, ${before.p[0][i]}); return true; })()`).catch(() => {});
        const xi = before.x[0].findIndex((v, k) => v !== after.x[0][k]);
        if (xi >= 0) await E(`(async () => { window.__app.unit.writeX(0, ${xi}, ${before.x[0][xi]}); return true; })()`).catch(() => {});
      }
      await idle();
    }
  }
}
for (const b of broken) console.log("  broken: " + b);
ok(total > 60, `sliders: ${total} sliders found over the tabs of part 1 and the global column`);
ok(broken.length === 0, `sliders: every slider can be dragged with the mouse and reaches its target; the simulated unit receives the parameter (${dragged} of ${total} fine)`);
ok(bipolarSeen >= 8 && plainSeen >= 20, `sliders: the fill bar follows the value: ${bipolarSeen} bipolar ones from their zero point, ${plainSeen} plain ones from the left`);
{   // the MULTI FILTER's depth sliders (the owner's broken ones once) are among the dragged, under the Force's names (2026-11-23: FILTERS, the MULTI FILTER card)
  await E("window.__app.setPartTab(0, null, 'filters'); true"); await idle(); await c.sleep(100);
  const list = await sliders(0);
  const want = ["MODE", "CUTOFF", "RESONANCE", "KEY TRACK", "FILTER ENV DEPTH", "LFO 1 DEPTH", "LFO 2 DEPTH"], cm = list.filter((s) => s.card === "MULTI FILTER").map((s) => s.lab.replace(/^\d/, "").toUpperCase());   // (2026-11-27: the editor's labels are Title Case, MODE first: the Force layout of 2026-11-23)
  ok(want.join() === cm.join(), `sliders: MULTI FILTER shows MODE, CUTOFF, RESONANCE, KEY TRACK, FILTER ENV DEPTH, LFO 1 DEPTH, LFO 2 DEPTH, all dragged above (${cm.join(", ")})`);
}
const errs = c.errors().filter((e) => !/favicon|"source":"network"/.test(JSON.stringify(e)));   /* (a missing favicon is no page error) */
for (const e of errs) console.log("  page error: " + String(JSON.stringify(e.params?.exceptionDetails?.exception?.description || e.params?.args?.map((a) => a.value) || e.params || e)).slice(0, 300));
ok(errs.length === 0, `sliders: no page errors (${errs.length})`);
await c.close();
server.close();
console.log(fails ? `\nSLIDER TESTS FAILED (${fails})` : "\nslider tests passed");
process.exit(fails ? 1 : 0);
