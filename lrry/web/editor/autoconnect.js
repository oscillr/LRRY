// SPDX-License-Identifier: GPL-3.0-only
import { Link } from "./link.js";
import { CMD, parseInfo } from "./proto.js";
export async function sysexGranted(nav = globalThis.navigator) {
  try { return (await nav.permissions.query({ name: "midi", sysex: true })).state === "granted"; } catch { return false; }
}
export const HINT = "Press Connect once: the browser asks to allow MIDI with SysEx. After that this page connects by itself.";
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
    } catch {   } finally { link.close(); }
  }
  return null;
}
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
