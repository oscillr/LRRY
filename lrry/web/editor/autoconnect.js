// SPDX-License-Identifier: GPL-3.0-only
import { whoAnswers, Updater } from "../fm1ota.js";
import { SMART, detectUnit } from "../installer_state.js";
export async function sysexGranted(nav = globalThis.navigator) {
  try { return (await nav.permissions.query({ name: "midi", sysex: true })).state === "granted"; } catch { return false; }
}
export const HINT = "Press Connect once: the browser asks to allow MIDI with SysEx. After that this page connects by itself.";
export async function findUnit(access) {
  const version = (a) => String.fromCharCode(...a.slice(0, a.indexOf(0)));
  const r = await whoAnswers(access, [0xF0, 0x7D, 0x46, 0x4C, 1, 0xF7],
    (d) => d[1] === 0x7D && d[2] === 0x46 && d[3] === 0x4C && d[4] === 1 && d.indexOf(0, 5) > 0 ? { info: d.slice(5, -1) } : null,
    { tries: 1, ms: 1500, accept: ({ info }) => /l\/?rry/i.test(version(info)) });
  if (r) { const v = version(r.value.info); return { input: r.input, output: r.output, version: v, info: r.value.info, unit: detectUnit(v) }; }
  const dev = await new Updater(access).find((id) => /^(?:ota-)?FM-1$/i.test(id.model));
  dev?.link.close();
  return { unit: detectUnit(null, dev?.id.model) };
}
export const notLrry = ({ kind }) => kind === "other" || kind === "update" ? SMART.detected[kind] : undefined;
export function watchUnit(access, { wanted, go, delay = 600, timer = setTimeout, clear = clearTimeout }) {
  const before = access.onstatechange;
  let tm = null;
  const here = new Set([...(access.inputs?.values() ?? []), ...(access.outputs?.values() ?? [])].filter((p) => p.state !== "disconnected").map((p) => p.id));
  access.onstatechange = (e) => {
    before?.(e);
    const p = e?.port;
    if (!p) return;
    if (p.state !== "connected") { here.delete(p.id); return; }
    if (here.has(p.id)) return;
    here.add(p.id);
    if (!wanted()) return;
    clear(tm);
    tm = timer(() => { if (wanted()) go(); }, delay);
  };
}
