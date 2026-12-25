// SPDX-License-Identifier: GPL-3.0-only
import { L } from "./layout.js";

const rgb = (h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16));
const hex = (c) => "#" + c.map((v) => Math.round(Math.min(255, Math.max(0, v))).toString(16).padStart(2, "0")).join("");
export const mix = (a, b, pct) => { const x = rgb(a), y = rgb(b); return hex(x.map((v, i) => v + (y[i] - v) * pct / 100)); };
export const lum = (h) => { const c = rgb(h).map((v) => { v /= 255; return v <= 0.03928 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4; }); return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; };
export const inkOn = (h) => (lum(h) > 0.4 ? "#000000" : "#ffffff");

export const palette = (i) => L.PALETTES.LIST[i] || L.PALETTES.LIST[L.PALETTES.DEFAULT];
export const paletteName = (i) => palette(i).name;

export function themeVars(i, part) {
  const p = palette(i), glob = part === 2;
  const page = p.gbg, panel = glob ? p.gsurf : p.surf, card = glob ? p.graise : p.raise, line = glob ? p.gline : p.line, text = p.text;
  const base = glob ? page : card;
  const acc = glob ? (p.g || text) : p.c[0];
  const dark = lum(page) < 0.4;
  return {
    "--bg": base, "--fg": text, "--dim": mix(base, text, L.PALETTES.DIM_PCT), "--line": mix(base, line, 55), "--panel": glob ? mix(page, panel, 100) : panel,
    "--acc": acc, "--accfg": inkOn(acc), "--page": page,
    "--warn": dark ? "#ff6b81" : "#b00020", "--ok": dark ? "#62d98a" : "#0a6b2d",
  };
}
export const isDark = (i) => lum(palette(i).gbg) < 0.4;

export const GREY = "#737073", GREY_TEXT = "#cfcccf";
export function look11Vars(i, part, _active, partColours = null) {
  const p = palette(i), col = partColours ?? [p.c[0]];
  if (lum(p.gbg) >= 0.4) return themeVars(i, part);
  if (part === 2) {
    const acc = "#cfcccf", card = "#171719";
    return { "--bg": card, "--fg": p.text, "--dim": "#a09da0", "--line": "#35343a", "--panel": "#0b0b0d", "--acc": acc, "--accfg": "#000000", "--page": "#0c0b0b", "--warn": "#ff6b81", "--ok": "#62d98a", "--base": "#101012" };
  }
  const acc = col[0];
  const base = "#101012", card = mix("#18181b", acc, 9), panel = mix("#0d0d0f", acc, 5);
  return {
    "--bg": card, "--fg": p.text, "--dim": "#a09da0", "--line": mix(card, acc, 34), "--panel": panel,
    "--acc": acc, "--accfg": inkOn(acc), "--page": "#0c0b0b", "--warn": "#ff6b81", "--ok": "#62d98a", "--base": base,
  };
}
