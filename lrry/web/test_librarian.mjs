// SPDX-License-Identifier: GPL-3.0-only
// The patch librarian (editor/patchrecord.js, patchfile.js, librarian.js) against the simulated unit (editor/mockunit.js):
// the stored record built / parsed, PATCH_RAW with the unit's rules, the "lrry-patches" file round trips, export / import plans with a safety copy and a verify,
// copy / swap / move.
//   node web/test_librarian.mjs      (use the emsdk node: the Homebrew one is broken here)
import { L, ID } from "./editor/layout.js";
import { MockUnit, MockLink, defaultPart } from "./editor/mockunit.js";
import { Unit } from "./editor/unit.js";
import { CMD } from "./editor/proto.js";
import { buildRecord, parseRecord, describeRecord, storeDefaults, PTF, parseXBlock, recordProblem, XB_DEFS, XB_BV_MAX, NX, WORST } from "./editor/patchrecord.js";
import { itemFromRecord, itemApprox, buildFile, stringifyFile, parseFile, sniff, toBase64, fromBase64 } from "./editor/patchfile.js";
import * as LIB from "./editor/librarian.js";
import { bkCrc } from "./fm1backup.js";

let fails = 0;
const ok = (c, what) => { console.log(`${what.padEnd(118)} ${c ? "ok" : "FAIL"}`); if (!c) fails++; };
const rejects = async (f, re) => { try { await f(); return false; } catch (e) { return re ? re.test(e.message) : true; } };
async function connect(opt = {}) { const m = new MockUnit(opt), u = new Unit(new MockLink(m)); await u.connect(); await u.listSlots(); return { m, u }; }
const same = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);

// ---- the stored record: built, parsed, the same form the unit writes
{
  const v = storeDefaults(); v[ID.P_TRIM] = 99; v[45] = 60; v[46] = 20;
  const rec = buildRecord({ name: "TEST ONE", cat: 3, values: v });
  const r = parseRecord(rec);
  ok(r.ok && r.name === "TEST ONE" && r.cat === 3 && r.slot === 0 && r.rev === 0 && same(r.values, v) && (rec[4] & PTF.CB), "record: built and parsed back (name, category, every value; slot and revision 0)");
  ok(rec[0] === rec.length && rec.length === 20 + 2 * rec[19] && rec[19] === 3, "record: sparse, three pairs for three values off the default, the length field is the length");
  const many = storeDefaults().map((d, i) => (i % 3 === 0 && i > 0 && i < 100 ? Math.min(d + 1, 120) : d));
  const rb = buildRecord({ name: "BITMAP", values: many }), pb = parseRecord(rb);
  ok((rb[4] & PTF.BM) && pb.ok && same(pb.values, many), "record: more than 16 values off the default use the bitmap form and come back the same");
  const bad = [(b) => b.slice(0, 10), (b) => { const c = b.slice(); c[4] &= ~PTF.CB; return c; }, (b) => { const c = b.slice(); c[7] = 0; return c; },
    (b) => { const c = b.slice(); c[0] = 3; return c; }, (b) => { const c = b.slice(); c[21] = 250; return c; }];
  ok(bad.every((f) => !parseRecord(f(rec)).ok), "record: a short, old-form, nameless, wrong-length or out-of-range record is refused");
  ok(storeDefault0(), "record: CUT, SLOPE and the two TRIGs and the DUCK CURVE have the store default 0 (upreset.c up_def), the others the editor's");
  ok((rec[4] & PTF.TR) && !parseRecord(rec).pairs.has(0), "record: a record built now has PTF_TR (the loudness is the TRIM) and never stores the mixer level (id 0)");
  { // a record of 0.2.14 .. 0.2.18 (no PTF_TR): its LEVEL (id 0) is read as the trim
    const old = rec.slice(); old[4] &= ~PTF.TR;
    const i = 20 + 2 * [...Array(old[19]).keys()].findIndex((k) => old[20 + 2 * k] === ID.P_TRIM); old[i] = 0;   // the pair (109, 99) becomes (0, 99): the LEVEL of the old form
    const po = parseRecord(old);
    ok(po.ok && po.values[ID.P_TRIM] === 99 && po.values[ID.P_LEVEL] === 104, "record: a record before PTF_TR reads its LEVEL as the trim (up_rec)");
  }
  const d = describeRecord(r);
  ok(d.category === "PAD" && Object.keys(d.params).length >= 3 && Object.values(d.params).some((x) => /kHz|Hz/.test(x)), "record: the readable dump names what differs and formats it as the unit does");
}
// ---- the extension block (firmware/src/up_xb.h): the bytes are written out by hand from the spec, not by the code under test
{
  const v = storeDefaults(); v[ID.P_TRIM] = 99;
  const base = buildRecord({ name: "XB BASE", cat: 2, values: v });   // fixed part, three pairs
  const FW_DEFS = [64, 65, 64, 64, 64, 64, 64, 65, 64, 64, 64, 74, 134, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 191, 191, 64, 64, 64, 64, 128, 64, 64, 128, 128, 128, 64, 64, 64, 64, 64, 64, 128, 128, 128, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 191, 64, 64, 64, 191, 64, 128, 128];   // up_xb.h XB_DEFS, NX 64
  const X0 = XB_DEFS.map((d) => d - 64);
  const withBlock = (blk, rec = base) => { const o = Uint8Array.from([...rec.slice(0, 20), ...blk, ...rec.slice(20)]); o[4] |= PTF.XB; o[0] = o.length & 255; o[1] = o.length >> 8; return o; };
  const noBlock = (rec) => !(rec[4] & PTF.XB) && same(rec, base);
  ok(XB_DEFS.length === NX && NX === 64 && XB_BV_MAX === 156 && WORST === 583 && !("SH" in PTF) && PTF.XB === 16 && PTF.ALL === 255 && XB_DEFS[1] === 65 && XB_DEFS[7] === 65 && XB_DEFS[11] === 74 && XB_DEFS[12] === 134 && XB_DEFS.filter((d) => d === 64).length === 47 && XB_DEFS.join() === FW_DEFS.join(), "xblock: PTF.XB is 16, 64 slots with the defaults of up_xb.h XB_DEFS (TWIN LINK and SUB OCTAVE 65, CYCLE RISE 74, FALL 134), at most 156 End B values, the biggest record 583 bytes");
  ok(noBlock(buildRecord({ name: "XB BASE", cat: 2, values: v, ext: X0, endb: null })) && noBlock(buildRecord({ name: "XB BASE", cat: 2, values: v, ext: null })),
     "xblock: every slot at its default and no End B: no block at all, the flag clear (the record is the one without ext)");
  const pr = parseRecord(base);
  ok(pr.ok && same(pr.xv, X0) && pr.endb === null, "xblock: a record without a block reads the 64 default slots and no End B");
  // (1) one slot off its default: SUB LEVEL (X6, wide id 134) = 10 -> [L 5][XV 1][tag 1][n 2][134][74]
  const e1 = X0.slice(); e1[6] = 10;
  const r1 = buildRecord({ name: "XB BASE", cat: 2, values: v, ext: e1 }), h1 = withBlock([5, 1, 1, 2, 134, 74]);
  const p1 = parseRecord(r1);
  ok(same(r1, h1) && r1.length === base.length + 6 && (r1[4] & PTF.XB) && r1[20] === 5 && p1.ok && p1.xv[6] === 10 && p1.xv.filter((x, k) => x !== X0[k]).length === 1 && p1.endb === null && p1.values[ID.P_TRIM] === 99,
     "xblock 1: one slot off its default is [05 01 01 02 86 4A] after the fixed part, and reads back");
  const e1b = X0.slice(); e1b[1] = 0;                  // TWIN LINK OFF is the off-default one (its default is ON)
  ok(same(buildRecord({ name: "XB BASE", cat: 2, values: v, ext: e1b }), withBlock([5, 1, 1, 2, 129, 64])) && parseRecord(withBlock([5, 1, 1, 2, 129, 64])).xv[1] === 0,
     "xblock 1: TWIN LINK OFF (default ON) is the pair (129, 64)");
  // (2) 16 slots off their default (not more than half of the 64: tag 1) and End B, amount 40, ids 3, 9, 130 with -10, 5, 70: tag 4 = [amount + 1][24 byte bitmap][value + 64 in id order]
  const bm = new Array(24).fill(0); bm[0] = 8; bm[1] = 2; bm[16] = 4;
  const T4 = [4, 28, 41, ...bm, 54, 69, 134], endb = { amount: 40, values: new Map([[130, 70], [3, -10], [9, 5]]) };
  const e2 = X0.map((d, k) => (k < 16 ? d + 1 + k : d));
  const blk2 = [65, 1, 1, 32, ...e2.slice(0, 16).flatMap((x, k) => [128 + k, x + 64]), ...T4];
  const r2 = buildRecord({ name: "XB BASE", cat: 2, values: v, ext: e2, endb }), p2 = parseRecord(r2);
  ok(blk2.length === 66 && same(r2, withBlock(blk2)) && r2.length === base.length + 66 && p2.ok && same(p2.xv, e2) && p2.endb.amount === 40 && p2.endb.values.size === 3 && p2.endb.values.get(3) === -10 && p2.endb.values.get(9) === 5 && p2.endb.values.get(130) === 70,
     "xblock 2: 16 slots off their default and End B with 3 values: block length 66 (L 65, tag 1 n 32, tag 4 n 28), slots in order, End B in id order, read back");
  ok(parseXBlock(r2, 20, r2.length - 20).length === 66 && parseXBlock(r2, 20, r2.length - 20).ok, "xblock 2: parseXBlock gives the block's length (1 + L)");
  // (2b) more than half of the 64 slots off their default: the dense tag 3 (up_xb.h xb_block_build): [L 97][XV 1][3][64][64 bytes][tag 4]
  const e2b = X0.map((d, k) => (d >= 120 ? d - 1 - (k % 5) : d + 1 + (k % 5))),   /* (a slot whose default is 127 steps down: the store holds at most 127) */ blk2b = [97, 1, 3, 64, ...e2b.map((x) => x + 64), ...T4];
  const r2b = buildRecord({ name: "XB BASE", cat: 2, values: v, ext: e2b, endb }), p2b = parseRecord(r2b);
  ok(blk2b.length === 98 && same(r2b, withBlock(blk2b)) && p2b.ok && same(p2b.xv, e2b) && p2b.endb.values.size === 3 && parseXBlock(r2b, 20, r2b.length - 20).length === 98,
     "xblock 2b: more than half of the 64 slots off their default is the dense tag 3 (64 bytes) with End B: block length 98 (L 97), read back");
  const B = (...body) => [body.length, ...body];       // a block from its body (XV and sections): L first
  // (3) unknown tags between known tags: skipped by their n (the old tag 2, the hand-set B edits, is one of them now)
  const blk3 = B(1, 1, 2, 128, 65, 9, 3, 7, 7, 7, 2, 2, 5, 70), r3 = withBlock(blk3), p3 = parseRecord(r3);
  ok(blk3[0] === 14 && p3.ok && p3.xv[0] === 1 && p3.endb === null && parseXBlock(r3, 20, r3.length - 20).unknownTags.join() === "9,2",
     "xblock 3: an unknown tag 9 and the retired tag 2 are skipped by their n; the known sections still read");
  // (4) a block whose L is one too long: refused
  const r4 = withBlock([6, 1, 1, 2, 134, 74]);
  ok(!parseRecord(r4).ok && !parseXBlock(r4.slice(0, 26), 20, 6).ok && !parseXBlock([6, 1, 1, 2, 134, 74], 0, 6).ok && !parseXBlock([5, 1, 1, 2, 134, 74], 0, 5).ok && parseXBlock([5, 1, 1, 2, 134, 74], 0, 6).ok,
     "xblock 4: a block whose L is one too long (past the record, or into the data behind it) is refused");
  // (5) a repeated tag 4 (and a repeated tag 1)
  ok(!parseRecord(withBlock(B(1, ...T4, ...T4))).ok && !parseRecord(withBlock(B(1, 1, 2, 128, 65, 1, 2, 129, 64))).ok && parseRecord(withBlock(B(1, ...T4))).ok,
     "xblock 5: a repeated tag 4, and a repeated tag 1, are refused");
  // (6) an unknown wide id inside tag 1 (200): the record loads, the id is skipped
  const r6 = withBlock(B(1, 1, 4, 200, 100, 129, 66)), p6 = parseRecord(r6);
  ok(p6.ok && p6.xv[1] === 2 && p6.xv.filter((x, k) => x !== X0[k]).length === 1, "xblock 6: an unknown wide id 200 in tag 1 is skipped (the record loads, the other slot is read)");
  const skip = (id) => parseRecord(withBlock(B(1, 1, 2, id, 70)));
  ok([192, 255, 127, 3].every((id) => skip(id).ok && same(skip(id).xv, X0)) && skip(143).xv[15] === 6, "xblock 6: wide ids 192, 255, 127 and 3 in tag 1 are not slots and are skipped; 143 is slot X15");
  ok(skip(191).ok && skip(191).xv[63] === 6, "xblock 6: wide id 191 in tag 1 is the last slot, X63 (NX 64)");
  // (7) End B with wide id 127 (bit 127 of the bitmap): refused (read and build); ids past 191 cannot be in it
  const bm127 = new Array(24).fill(0); bm127[15] = 0x80;
  ok(!parseRecord(withBlock(B(1, 4, 26, 41, ...bm127, 70))).ok && await rejects(async () => buildRecord({ name: "X", values: storeDefaults(), endb: { amount: 1, values: new Map([[127, 1]]) } }), /127/)
     && await rejects(async () => buildRecord({ name: "X", values: storeDefaults(), endb: { amount: 1, values: new Map([[200, 1]]) } }), /200/), "xblock 7: an End B value of wide id 127 is refused (parse and build); 200 is past the bitmap (0..191)");
  // the other ways a block is damaged
  const bm3 = new Array(24).fill(0); bm3[0] = 8;
  const dmg = [[[0], "L 0"], [B(2), "XV 2"], [B(0), "XV 0"], [B(1, 1, 3, 128, 65, 1), "odd n in tag 1"], [B(1, 1, 2, 128, 192), "tag 1 value over 191"],
    [B(1, 4, 26, 41, ...bm3, 192), "tag 4 value over 191"], [B(1, 4, 26, 0, ...bm3, 70), "AMOUNT + 1 of 0"], [B(1, 4, 26, 102, ...bm3, 70), "AMOUNT + 1 of 102"], [B(1, 4, 25, 41, ...bm3), "a bit and no value"],
    [B(1, 4, 27, 41, ...bm3, 70, 70), "a value and no bit"], [B(1, 4, 5, 41, 0, 0, 0, 0), "a tag 4 shorter than its bitmap"], [B(1, 9, 9, 1), "a section runs past the block"], [B(1, 9), "a section header cut off"], [B(1, 7, 1, 1), "(an unknown tag is fine)"]];
  ok(dmg.slice(0, -1).every(([blk]) => !parseRecord(withBlock(blk)).ok) && parseRecord(withBlock(dmg.at(-1)[0])).ok, `xblock: damaged blocks are refused (${dmg.slice(0, -1).map((d) => d[1]).join(", ")}); an unknown tag alone is not damage`);
  { const ids = [...Array(192).keys()].filter((k) => k !== 127).slice(0, XB_BV_MAX), big = parseRecord(buildRecord({ name: "BIG END B", values: v, endb: { amount: 100, values: new Map(ids.map((k) => [k, k % 100])) } }));
    ok(big.ok && big.endb.values.size === 156 && big.endb.amount === 100 && await rejects(async () => buildRecord({ name: "X", values: v, endb: { amount: 1, values: new Map([...Array(157).keys()].map((k) => [k + (k >= 127 ? 1 : 0), 0])) } }), /156/), "xblock: exactly 156 End B values are fine, 157 are refused when building"); }
  ok(parseRecord(withBlock(B(1))).ok && same(parseRecord(withBlock(B(1))).xv, X0), "xblock: a block with no section (only XV) is a block the firmware's xb_block_ok takes");
  { const short = base.slice(0, 20); short[4] = PTF.XB | PTF.CB | PTF.TR; short[19] = 0; short[0] = 20; short[1] = 0;
    ok(!parseRecord(short).ok && !parseRecord(Uint8Array.from([...short, 0])).ok, "xblock: a record with the flag and no room for the block's length byte is refused, not misread"); }
  // build refusals and clamping
  ok(await rejects(async () => buildRecord({ name: "X", values: storeDefaults(), ext: [0] }), /64/) && await rejects(async () => buildRecord({ name: "X", values: storeDefaults(), endb: { amount: 101, values: new Map() } }), /0 to 100/),
     "xblock: building a short slot list (NX 64) or an End B amount over 100 is refused");
  const rc = parseRecord(buildRecord({ name: "CLAMP", values: storeDefaults(), ext: X0.map((d, k) => (k === 6 ? 500 : d)), endb: { amount: 0, values: new Map([[9, -500], [131, 127]]) } }));
  ok(rc.ok && rc.xv[6] === 127 && rc.endb.values.get(9) === -64 && rc.endb.values.get(131) === 127 && rc.endb.amount === 0, "xblock: values are held to -64 .. +127 as xb_pack does");
  ok(recordProblem(r2) === null && recordProblem(r1) === null && recordProblem(r4) !== null, "xblock: recordProblem (the unit's pt_rec_ok) takes the good records and refuses the bad one");
  const d2 = describeRecord(p2);
  ok(Object.keys(d2.ext).length === 16 && // (X0 .. X15 are the ones off their default in e2)
      d2.ext["X6 SUB LEVEL"] === String(e2[6]) && d2.endb === 3 && d2.carries.some((c) => /End B/.test(c)) && Object.keys(describeRecord(pr).ext).length === 0 && describeRecord(pr).endb === 0,
     "xblock: describeRecord lists the slots off their default by name and the number of End B values");
}
function storeDefault0() { const d = storeDefaults(); return d[45] === 0 && d[48] === 0 && d[84] === 0 && d[92] === 0 && d[105] === 0 && d[ID.P_LEVEL] === 104 && d[ID.P_TRIM] === L.TP[ID.P_TRIM].def; }

// ---- PATCH_RAW against the simulated unit: the unit's rules
{
  const { m, u } = await connect();
  ok(u.info.patchRaw === true && LIB.hasRaw(u), "PATCH_RAW: the unit says so in INFO (tag 5A 01)");
  ok((await LIB.rawRead(u, 7)) === null, "PATCH_RAW: a slot that holds its sound has no record");
  const rec0 = await LIB.rawRead(u, 0);
  ok(rec0 && parseRecord(rec0).ok && parseRecord(rec0).name === "WARM PAD" && rec0[2] === 0 && rec0[3] === 0, "PATCH_RAW: a saved slot reads whole (name, slot and revision bytes zero)");
  await LIB.rawWrite(u, 30, rec0);
  const back = await LIB.rawRead(u, 30);
  ok(same(back, rec0) && m.patches.get(30).name === "WARM PAD", "PATCH_RAW: written into another slot, read back the same bytes");
  await u.listSlots();
  ok(u.slots[30].saved && u.slots[30].name === "WARM PAD", "PATCH_RAW: UP_LIST shows the new slot saved with the record's name");
  const bytes = rec0.slice(); bytes.fill(0, 7, 19); bytes.set(Buffer.from("RENAMED"), 7);
  await LIB.rawWrite(u, 30, bytes); ok(parseRecord(await LIB.rawRead(u, 30)).name === "RENAMED", "PATCH_RAW: a rename through the bytes");
  m.playing = true;
  ok(await rejects(() => LIB.rawWrite(u, 31, rec0), /playing/), "PATCH_RAW: refused while the unit plays (rc 3)");
  ok(!m.patches.has(31) && (await LIB.rawRead(u, 0)) !== null, "PATCH_RAW: ..nothing was written, reading still works while it plays");
  m.playing = false;
  ok(await rejects(() => LIB.rawWrite(u, 128 - 1, new Uint8Array(30)), /refused/), "PATCH_RAW: a record the store would not read is refused at the commit (rc 1)");
  ok(!m.patches.has(127) && m.log.filter((x) => x.startsWith("raw write")).length === 2, "PATCH_RAW: ..and nothing was written");
  // transfer rules: a wrong CRC, out of order, no begin, abort
  const raw = (a) => u.req(CMD.PATCH_RAW, a);
  const begin = (slot, len, c) => raw([2, slot, len & 127, len >> 7, ...c]);
  const b5 = (n) => Array.from({ length: 5 }, (_, i) => (n >>> (7 * i)) & (i === 4 ? 15 : 127));
  ok((await begin(5, rec0.length, b5(bkCrc(rec0))))[2] === 0 && (await raw([4, 5]))[2] === 2, "PATCH_RAW: a commit before all bytes arrived: rc 2");
  ok((await raw([3, 5, 0, 0, 0]))[2] === 5, "PATCH_RAW: a piece after a failed commit is stale (rc 5)");
  ok((await begin(5, 100, b5(1)))[2] === 0 && (await raw([3, 5, 1, 0, 0, 0]))[2] === 1 && (await raw([5, 5]))[2] === 0 && (await raw([3, 5, 0, 0, 0]))[2] === 5, "PATCH_RAW: out of order is rc 1, abort ends the transfer");
  ok((await begin(128, 100, b5(0)))[2] === 1 && (await begin(0, 19, b5(0)))[2] === 1 && (await begin(0, 584, b5(0)))[2] === 1 && (await begin(0, 583, b5(0)))[2] === 0 && (await raw([5, 0]))[2] === 0 && (await raw([9, 0]))[2] === 1, "PATCH_RAW: slot 128, a length under 20 or over the biggest record (PT_WORST 583; 583 itself is accepted), an unknown op: rc 1");
}

// ---- the file: round trips
{
  const { u } = await connect();
  const items = await LIB.readItems(u, [0, 1, 5, 7]);
  ok(items[0].kind === "record" && items[1].kind === "record" && items[3].kind === "approx" && items[0].number === 1 && items[0].name === "WARM PAD", "export: a saved slot is its record (lossless), an unsaved slot an approximate copy of its values");
  const text = stringifyFile(buildFile(items, { firmware: u.info.version, source: "unit" }));
  const f = JSON.parse(text);
  ok(f.format === "lrry-patches" && f.version === 1 && f.patches.length === 4 && f.patches[0].record && f.patches[0].crc32 && f.patches[0].params && f.patches[3].approximate === true && f.patches[3].values.length === L.P_COUNT && !f.patches[3].record, "file: format, version, firmware, per patch name / category / base64 record / CRC-32 / readable params; a unsaved slot has its values");
  ok(!("engine" in f.patches[0]) && f.patches[0].category === "PAD" && f.patches[0].number === 1 && f.firmware === u.info.version, "file: no engine is written (byte 5 of the record is reserved), the category is a name, the number is the #NN of the slot");
  const r = parseFile(text);
  ok(r.ok && r.items.length === 4 && r.problems.length === 0 && same(r.items[0].record, items[0].record) && r.items[3].kind === "approx" && same(r.items[3].values, items[3].values), "file: read back, every record the same bytes, the values of the copy the same");
  const t2 = JSON.parse(text); t2.patches[0].record = t2.patches[0].record.replace(/^./, (c) => (c === "A" ? "B" : "A"));
  const r2 = parseFile(JSON.stringify(t2));
  ok(r2.ok && r2.items.length === 3 && /checksum/.test(r2.problems[0]), "file: a record that fails its CRC-32 is left out with the reason");
  const t3 = JSON.parse(text); t3.patches[1].engine = "WAVE";
  ok(parseFile(JSON.stringify(t3)).items.length === 4 && parseFile(JSON.stringify(t3)).problems.length === 0, "file: an engine name in an older file is read past (no engine is checked or written any more)");
  ok(!parseFile("{").ok && !parseFile('{"format":"x"}').ok && /version 9/.test(parseFile('{"format":"lrry-patches","version":9,"patches":[]}').error), "file: not JSON, another format, a newer version: refused with a reason");
  ok(sniff(new TextEncoder().encode(text)) === "patches" && sniff(Uint8Array.from([0xf0, 0x43, 0, 9, 0x20, 0, 1])) === "unknown" && sniff(Uint8Array.from([0x52, 0x49, 0x46, 0x46, 0])) === "unknown", "file: a dropped file is told by its bytes (patches, DX7 sysex, wavetable, WAV)");
  ok(same(fromBase64(toBase64(Uint8Array.from([0, 255, 128, 7]))), [0, 255, 128, 7]), "file: base64 round trip");
}

// ---- import: targets, plan, safety copy, verify, progress, failure
{
  const { m, u } = await connect();
  const src = await LIB.readItems(u, [0, 1, 5, 64]);
  ok(same(LIB.chooseTargets(u, src, { mode: "same" }), [0, 1, 5, 64]), "targets: the same slot numbers as the file");
  ok(same(LIB.chooseTargets(u, src, { mode: "from", start: 10 }), [10, 11, 12, 13]), "targets: consecutive from the slot the user picked");
  ok(same(LIB.chooseTargets(u, src, { mode: "from", start: 0, skipSaved: true }), [2, 3, 4, 6]), "targets: consecutive, skipping the slots that hold a saved patch");
  ok(same(LIB.chooseTargets(u, src, { mode: "from", start: 126 }), [126, 127, null, null]), "targets: running past slot 128 leaves the rest without a place");
  let plan = LIB.makePlan(u, src, [0, 1, 1, null]);
  ok(plan.problems.length === 2 && /both go to #2/.test(plan.problems[0]) && /no slot/.test(plan.problems[1]), "plan: two patches to one slot and a patch without a place are reported");
  plan = LIB.makePlan(u, src, [20, 21, 22, 23]);
  ok(plan.problems.length === 0 && plan.writes.length === 4 && plan.savedLost === 0 && plan.writes[0].replaces.label === "#21" && !plan.writes[0].replaces.saved, "plan: four writes onto unsaved slots lose nothing saved");
  const plan2 = LIB.makePlan(u, src, [0, 1, 5, 64]);
  ok(plan2.savedLost === 4 && LIB.confirmLines(plan2).length === 4 && /#1 "WARM PAD" \(saved\) becomes "WARM PAD"/.test(LIB.confirmLines(plan2)[0]), "plan: overwriting saved slots is listed one by one (slot, what it holds, what it becomes)");
  // run: safety copy first (4 slots replaced), progress, verify
  let safe = null; const prog = [];
  const res = await LIB.runPlan(u, plan2, { safety: async (text, items) => { safe = { text, items }; }, onProgress: (p) => prog.push(p) });
  ok(res.done.length === 4 && !res.failed && res.mismatched.length === 0, "run: four writes done and verified");
  ok(safe && safe.items.length === 4 && parseFile(safe.text).items.length === 4 && /safety/.test(JSON.parse(safe.text).source), "run: a safety copy of the four saved patches it replaces was handed over before the first write");
  ok(prog.filter((p) => p.phase === "write").length === 4 && prog.at(-1).phase === "done" && prog[0].total === 4, "run: progress is reported per slot and at the end");
  // a mismatch is noticed: the unit keeps something else than was sent
  const mine = await LIB.readItem(u, 0); const alt = { ...mine, crc: mine.crc ^ 1 };
  ok(!(await LIB.verifyItem(u, 0, alt)) && (await LIB.verifyItem(u, 0, mine)), "verify: a record the unit holds differently is noticed (CRC)");
  // no safety copy for fewer than four slots; one for four or more only when something saved is lost
  let called = 0;
  await LIB.runPlan(u, LIB.makePlan(u, src.slice(0, 2), [0, 1]), { safety: async () => { called++; } });
  await LIB.runPlan(u, LIB.makePlan(u, src, [40, 41, 42, 43]), { safety: async () => { called++; } });
  ok(called === 0, "run: no safety copy for fewer than four slots, none when nothing saved is replaced");
  // a failure stops the run; what was written stays
  m.fail = { cmd: 84, op: 4, rc: 4 };
  const res2 = await LIB.runPlan(u, LIB.makePlan(u, src, [50, 51, 52, 53]), {});
  ok(res2.failed?.slot === 50 && res2.done.length === 0 && /flash/.test(res2.failed.error.message), "run: a flash failure at the first slot stops the run with the unit's reason (the slot is as it was)");
  m.fail = null;
  m.playing = true;
  const res3 = await LIB.runPlan(u, LIB.makePlan(u, src, [60, 61, 62, 63]), {});
  ok(res3.failed && /playing/.test(res3.failed.error.message) && !m.patches.has(60), "run: refused while the unit plays; nothing written");
  m.playing = false;
  // an approximate copy (the unit's sound) goes through UP_PUT
  const fac = (await LIB.readItems(u, [100]))[0];
  const r4 = await LIB.runPlan(u, LIB.makePlan(u, [fac], [101]), {});
  ok(r4.done.length === 1 && u.slots[101].saved && u.slots[101].name === fac.name  && m.log.includes("put 101"), "copy of the unit's sound: written with UP_PUT (an approximate copy), verified by its values");
  // an older unit without PATCH_RAW: records cannot be taken whole
  const old = await connect({ patchRaw: false });
  ok(!LIB.hasRaw(old.u) && LIB.makePlan(old.u, src, [1, 2, 3, 4]).problems.length === 4 && /whole/.test(LIB.makePlan(old.u, src, [1, 2, 3, 4]).problems[0]), "an older firmware: a patch file cannot be imported whole (reported per patch), the editor still works");
  const oi = (await LIB.readItems(old.u, [0, 5]));
  ok(oi.every((x) => x.kind === "approx") && oi[0].name === "WARM PAD", "an older firmware: export gives approximate copies (UP_GET values)");
}

// ---- copy, move, swap
{
  const { m, u } = await connect();
  const A = await LIB.rawRead(u, 0), B = await LIB.rawRead(u, 1);
  ok((await LIB.swapSlots(u, 0, 1)).both && same(await LIB.rawRead(u, 0), B) && same(await LIB.rawRead(u, 1), A), "swap: two saved patches change places, bit for bit");
  await LIB.swapSlots(u, 1, 0);
  const r = await LIB.swapSlots(u, 0, 9);
  ok(r.moved && !r.both && (await LIB.rawRead(u, 0)) === null && same(await LIB.rawRead(u, 9), A) && !u.slots[0].saved && u.slots[9].saved, "swap with an unsaved slot: the patch moves, its old place shows its own sound again");
  const r2 = await LIB.swapSlots(u, 4, 9);
  ok(r2.moved && same(await LIB.rawRead(u, 4), A) && (await LIB.rawRead(u, 9)) === null && u.slots[4].saved && !u.slots[9].saved, "swap: an unsaved slot first and the saved patch second: the patch moves the other way");
  ok(!(await LIB.swapSlots(u, 30, 31)).moved, "swap: two unsaved slots: nothing to do");
  ok(LIB.swapLines(u, 4, 0).length === 2 && /moves to/.test(LIB.swapLines(u, 4, 0)[0]) && /change places/.test(LIB.swapLines(u, 1, 4)[0]), "swap: the confirm text says what happens in both cases");
  const copyPlan = await LIB.planCopy(u, 4, 20);
  await LIB.runPlan(u, copyPlan, {});
  ok(same(await LIB.rawRead(u, 20), await LIB.rawRead(u, 4)) && u.slots[4].saved, "copy: the source stays, the target holds the same record");
  void m;
}

console.log(fails ? `\nLIBRARIAN TESTS FAILED (${fails})` : "\nlibrarian tests passed");
process.exit(fails ? 1 : 0);
