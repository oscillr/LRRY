// SPDX-License-Identifier: GPL-3.0-only
import { L, ID, descOf, xdescOf, dstOffered, dlyMode, twinComb, lockKind, lockTarget } from "./layout.js";
import { longDesc, MATRIX_GROUPS, GROUP_WORD, matrixDstFull } from "./labels.js";

const PID = { 2: ID.P_MF_CUTOFF, 5: ID.P_PAN, 6: 33, 7: 34, 8: 35, 9: 36, 10: ID.P_LRATE, 11: 13, 21: ID.P_L2RATE, 23: ID.P_PATCH_LEVEL,
  32: ID.P_FE_ATK, 33: ID.P_FE_DEC, 34: ID.P_FE_SUS, 35: ID.P_FE_REL, 36: ID.P_FE_FLT, 38: 46, 46: ID.P_MF_MODE, 47: ID.P_ATK, 48: ID.P_DEC, 49: ID.P_SUS, 50: ID.P_REL, 51: ID.P_TW_CUTOFF, 52: ID.P_TW_RES, 53: ID.P_DA_DRIVE, 54: ID.P_BLEND };
export const SUB_SLOT = 6;
export function targetOfDst(d) {
  const M = L.MD;
  if (d <= 0) return 0;
  const k = lockKind(d);
  return k === "virtual" || k === "extension" ? lockTarget(d) : PID[d] ?? 0;
}
const REV = new Map(); for (let d = 1; d < 57; d++) { const t = targetOfDst(d); if (t) REV.set(t, d); }
export const dstOfTarget = (tid) => REV.get(tid) ?? 0;
export const DST_ORDER = MATRIX_GROUPS.dst.flatMap(([, vs]) => vs).filter((d) => targetOfDst(d));
export const orderOfTarget = (tid) => { const i = DST_ORDER.indexOf(dstOfTarget(tid)); return i < 0 ? 999 : i; };
export const offeredDsts = (part, g, wide) => DST_ORDER.filter((d) => dstOffered(part, d, g) && (wide || targetOfDst(d) < 128));

export function dstName(part, d, g) {
  return matrixDstFull(part, d, g);
}
export const dstNameInGroup = (part, d, g) => { const n = dstName(part, d, g), w = GROUP_WORD[d]; return w && n.startsWith(w) ? n.slice(w.length) : n; };

export const VIRT_DESC = { label: "AMOUNT", fmt: 2, min: -64, max: 63, def: 0, fk: 3, unit: "", names: null, order: null };
export function valueDesc(part, tid) {
  if (tid >= 192) return VIRT_DESC;
  if (tid === 128 + SUB_SLOT) return longDesc(xdescOf(part, SUB_SLOT), `x${SUB_SLOT}`);
  return longDesc(descOf(part, tid), tid);
}
export function ownValue(part, tid) {
  const d = valueDesc(part, tid);
  const v = tid >= 192 ? 0 : tid === 128 + SUB_SLOT ? part.x?.[SUB_SLOT] ?? d.def : part.p[tid];
  return Math.min(d.max, Math.max(d.min, v ?? d.def));
}
const stepMemo = new Map();
export const stepDesc = (max) => { max = Math.min(64, Math.max(1, max)); if (!stepMemo.has(max)) stepMemo.set(max, { label: "STEP", fmt: 1, min: 1, max, def: 1, fk: -1, unit: "", names: null, order: null }); return stepMemo.get(max); };
