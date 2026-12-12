// SPDX-License-Identifier: GPL-3.0-only
// Auto-connect (0.2.20): a browser asks for MIDI with SysEx on a click, once. When the page already has it, the editor connects by itself at load and
// when the unit is plugged in later. No protocol, no request: the Connect button's own code does the connecting (the pages pass it as go).
import { Link } from "./link.js";
import { CMD, parseInfo } from "./proto.js";
export async function sysexGranted(nav = globalThis.navigator) {
  try { return (await nav.permissions.query({ name: "midi", sysex: true })).state === "granted"; } catch { return false; }   // no Permissions API / MIDI name: not granted
}
export const HINT = "Press Connect once: the browser asks to allow MIDI with SysEx. After that this page connects by itself.";
// findUnit (owner 2026-12-09): the computer may keep another name for the unit's port (a Mac that met DUELL in that USB socket calls it
// "FM-1 DUELL"), so the name is only a hint: ports named L/RRY are asked first, then every other in / out pair of one name; the first that
// answers INFO with a L/RRY version is the unit. Returns { input, output, version } or null. The probe is the INFO request only (as the installer's).
const named = (p) => /l\/?rry|larry/i.test(p?.name || "");
export async function findUnit(access, { timeout = 800 } = {}) {
  const live = (p) => p.state !== "disconnected";
  const outs = [...access.outputs.values()].filter(live);
  const ins = [...access.inputs.values()].filter(live).sort((a, b) => named(b) - named(a));
  for (const input of ins) {
    const output = outs.find((o) => o.name === input.name);
    if (!output) continue;
    const link = new Link(input, output);
    try {
      const { version } = parseInfo(await link.request([CMD.INFO, []], { timeout }));
      if (/l\/?rry/i.test(version)) return { input, output, version };
    } catch { /* no answer, or not a L/RRY answer: the next port */ } finally { link.close(); }
  }
  return null;
}
// access.onstatechange: a port that appears while wanted() is true calls go() (once, 600 ms after the last such event: input and output come apart);
// any port, not only one named L/RRY (owner 2026-12-09: the name may be another firmware's); go() runs findUnit, which asks it
// the handler it replaces (the page's "lost" one) still runs first
export function watchUnit(access, { wanted, go, delay = 600, timer = setTimeout, clear = clearTimeout }) {
  const before = access.onstatechange;
  let tm = null;
  access.onstatechange = (e) => {
    before?.(e);
    if (e?.port?.state !== "connected" || !wanted()) return;
    clear(tm);
    tm = timer(() => { if (wanted()) go(); }, delay);
  };
}
