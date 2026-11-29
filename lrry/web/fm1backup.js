// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
// Local, complete musical archives. Requests name whitelisted objects, never flash addresses.
// The object ids of the units' archives. The firmware (editor_backup.c ED_BK_IDS) lists exactly 0 (the music), 1 (the settings) and 21..23 (the pattern slots); the patches
// travel one at a time as id 40 (the editor's Backup page). The installer saves these five; the editor's Backup page (editor/lrrybackup.js) writes the "lrry-backup" file.
export const BACKUP_IDS = [0, 1, 21, 22, 23];
const OBJ_MAX = 3840;
// INFO (cmd 1) as the installer needs it: the version string, and the capability tags that follow the names count (0 now), NPART and the song-rows byte
// (older firmware sent 16 song rows, L/RRY sends 0: the byte is skipped, never compared). Tags are `id 01 value...` of the lengths below.
// caps = the `42 01 caps` value (bit 0 bounded full backup, bit 2 pattern slots, bit 4 16 patch chunks, bit 5 patches as records); null when the unit has no such tag.
const INFO_TAG_LEN = { 0x55: 3, 0x4d: 4, 0x42: 3, 0x46: 4, 0x53: 3, 0x50: 3, 0x4e: 3, 0x52: 3, 0x4c: 3, 0x41: 4, 0x54: 3, 0x56: 3, 0x43: 3, 0x58: 4, 0x5a: 3 };
export function parseInfo(a) {
  let pos = a.indexOf(0); if (pos < 0) throw new Error("Invalid INFO");
  const version = String.fromCharCode(...a.slice(0, pos)); pos++;
  const names = a[pos]; pos += 5;                      // a count of names: 0 now (older firmware listed its engines here)
  for (let i = 0; i < names; i++) { const end = a.indexOf(0, pos); if (end < 0) throw new Error("Invalid INFO"); pos = end + 1; }
  pos += 2;                                            // NPART, song rows
  const tags = new Map();
  while (pos < a.length && INFO_TAG_LEN[a[pos]] && a[pos + 1] === 1 && pos + INFO_TAG_LEN[a[pos]] <= a.length) {
    tags.set(a[pos], a.slice(pos + 2, pos + INFO_TAG_LEN[a[pos]])); pos += INFO_TAG_LEN[a[pos]];
  }
  const caps = tags.has(0x42) ? tags.get(0x42)[0] : null;
  return { version, tags, caps, patchCap: tags.has(0x58) ? tags.get(0x58)[0] | tags.get(0x58)[1] << 7 : null };
}
export const BACKUP_CMD = { LIST: 65, GET: 66, PUT: 67 };
const BACKUP_CHUNK = 256;
export const bkU32 = (n) => Array.from({ length: 5 }, (_, i) => (n >>> (i * 7)) & (i === 4 ? 15 : 127));
export const bkR32 = (a, off = 0) => {
  if (a.length < off + 5 || a[off + 4] > 15) throw new Error("Invalid archive number");
  return (a[off] | a[off + 1] << 7 | a[off + 2] << 14 | a[off + 3] << 21 | a[off + 4] << 28) >>> 0;
};
export function bkPack(bytes) {
  const a = [];
  for (let off = 0; off < bytes.length; off += 7) {
    const chunk = bytes.subarray(off, off + 7);
    a.push(chunk.reduce((m, b, i) => m | (b >>> 7) << i, 0), ...chunk.map((b) => b & 127));
  }
  return a;
}
export function bkUnpack(a, size) {
  const out = new Uint8Array(size); let i = 0, j = 0;
  while (j < size) {
    const n = Math.min(7, size - j), mask = a[i++];
    if (mask == null || mask >>> n) throw new Error("Invalid archive bytes");
    for (let k = 0; k < n; k++) {
      if (a[i] == null || a[i] > 127) throw new Error("Short archive chunk");
      out[j++] = a[i++] | (mask >>> k & 1) << 7;
    }
  }
  if (i !== a.length) throw new Error("Trailing archive bytes");
  return out;
}
export function bkCrc(bytes) {
  let c = 0xffffffff;
  for (const b of bytes) {
    c ^= b;
    for (let k = 0; k < 8; k++) c = c >>> 1 ^ (c & 1 ? 0xedb88320 : 0);
  }
  return (~c) >>> 0;
}
function bkCheck(rc) {
  if (rc) throw new Error(({ 1: "Invalid archive object", 2: "Archive data failed validation", 3: "Stop playback first", 4: "Flash write failed", 5: "Start a fresh backup" })[rc] || `Archive error ${rc}`);
}
export function bkManifest(a) {
  if (a[0] !== 1) throw new Error("Unsupported archive protocol");
  bkCheck(a[1]);
  const ids = BACKUP_IDS;
  if (a[2] !== ids.length || a.length !== 3 + a[2] * 11) throw new Error("Incomplete archive manifest");
  return ids.map((id, i) => {
    const p = 3 + i * 11;
    if (a[p] !== id) throw new Error("Unexpected archive object");
    const size = bkR32(a, p + 1), crc = bkR32(a, p + 6);
    if (size > OBJ_MAX || (!size && crc)) throw new Error("Archive object too large");
    return { id, size, crc };
  });
}
const bkBase64 = (bytes) => { let s = ""; for (const b of bytes) s += String.fromCharCode(b); return btoa(s); };
export function readBackup(file) {
  if (typeof file === "string") file = JSON.parse(file);
  const ids = file && Array.isArray(file.objects) && file.objects.length === BACKUP_IDS.length ? BACKUP_IDS : null;
  if (!file || file.format !== "lrry-backup" || file.version !== 1 || !ids)
    throw new Error("Not a complete FM-1 backup");
  const objects = file.objects.map((o, i) => {
    if (!o || o.id !== ids[i] || !Number.isInteger(o.size) || o.size < 0 || o.size > OBJ_MAX ||
        !Number.isInteger(o.crc) || o.crc < 0 || o.crc > 0xffffffff || typeof o.data !== "string" ||
        o.data.length !== 4 * Math.ceil(o.size / 3) || !/^(?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=)?$/.test(o.data))
      throw new Error("Invalid backup object");
    const bytes = Uint8Array.from(atob(o.data), (c) => c.charCodeAt(0));
    if (bytes.length !== o.size || bkCrc(bytes) !== o.crc) throw new Error("Backup checksum mismatch");
    return { ...o, bytes };
  });
  if (!objects[0].size || !objects[1].size) throw new Error("Backup is missing the current music or settings");
  return { ...file, objects };
}
export async function captureBackup(request, firmware, onProgress = () => {}) {
  const manifest = bkManifest(await request([BACKUP_CMD.LIST, []], { timeout: 3000, retries: 0 }));
  const objects = [], total = manifest.reduce((n, o) => n + o.size, 0); let done = 0;
  for (const o of manifest) {
    const bytes = new Uint8Array(o.size);
    for (let off = 0; off < o.size; off += BACKUP_CHUNK) {
      const size = Math.min(BACKUP_CHUNK, o.size - off);
      const a = await request([BACKUP_CMD.GET, [o.id, ...bkU32(off), size & 127, size >>> 7]], { timeout: 1000, retries: 1 });
      bkCheck(a[1]);
      if (a[0] !== o.id || bkR32(a, 2) !== off || (a[7] | a[8] << 7) !== size) throw new Error("Unexpected backup reply");
      bytes.set(bkUnpack(a.slice(9), size), off);
      done += size; onProgress(done, total);
    }
    if (bkCrc(bytes) !== o.crc) throw new Error("The device changed during backup. Try again while stopped.");
    objects.push({ ...o, data: bkBase64(bytes) });
  }
  const file = { format: "lrry-backup", version: 1, firmware, created: new Date().toISOString(), objects };
  readBackup(file); return file;
}
export async function restoreBackup(request, file, onProgress = () => {}) {
  const archive = readBackup(file); // Validate every byte before the first destructive request.
  const total = archive.objects.reduce((n, o) => n + o.size, 0); let done = 0;
  const ask = async (r, o = {}) => request(r, { timeout: 4000, retries: 0, ...o });
  const put = async (args) => { const a = await ask([BACKUP_CMD.PUT, args]); bkCheck(a[2]); return a; };
  // Restore live music last. Other objects commit individually; a disconnect can leave a partial restore.
  for (const o of [...archive.objects.slice(2), archive.objects[1], archive.objects[0]]) {
    await put([0, o.id, ...bkU32(o.size), ...bkU32(o.crc)]);
    try {
      for (let off = 0; off < o.size; off += BACKUP_CHUNK) {
        const chunk = o.bytes.subarray(off, off + BACKUP_CHUNK);
        await put([1, o.id, ...bkU32(off), ...bkPack(chunk)]);
        done += chunk.length; onProgress(done, total);
      }
      await put([2, o.id]);
    } catch (e) { await put([3, o.id]).catch(() => {}); throw e; }
  }
  return archive;
}

// ERASE_ALL (0.2.2, EDITOR_PROTOCOL.md "ERASE ALL"): the same erase as MENU > SYSTEM > ERASE DATA on the unit. The unit
// refuses it unless the payload is exactly these nine bytes ("ERASE ALL"), and while it plays. Resolves with the unit's rc
// (0 erased: the unit restarts by itself ~0.7 s later; 1 refused; 3 playing; 4 flash failed). A unit without the op does not
// answer: the request times out and rejects.
export const ERASE_CMD = 80;
export const ERASE_TOKEN = Array.from("ERASE ALL", (c) => c.charCodeAt(0));
export async function eraseAllData(request) {
  const a = await request([ERASE_CMD, ERASE_TOKEN], { timeout: 20000, retries: 0 });
  return a[0];
}

// Installer connection: no editor page or watcher owns this input simultaneously.
export class BackupConnection {
  constructor(input, output) {
    this.input = input; this.output = output; this.pending = null;
    input.onmidimessage = (e) => {
      const d = e.data;
      if (d.length < 6 || d[0] !== 240 || d[1] !== 125 || d[2] !== 70 || d[3] !== 76 || d.at(-1) !== 247) return;
      if (this.pending?.cmd === d[4]) { const p = this.pending; this.pending = null; clearTimeout(p.timer); p.resolve(Array.from(d.slice(5, -1))); }
    };
  }
  async request([cmd, args], opt = {}) {
    if (this.pending || this.closed || this.input.state === "disconnected" || this.output.state === "disconnected") throw new Error("Backup connection closed or busy");
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => { this.pending = null; reject(new Error("Backup timed out. Keep the FM-1 connected and stopped.")); }, opt.timeout || 1200);
      this.pending = { cmd, timer, resolve, reject };
      try { this.output.send([240, 125, 70, 76, cmd, ...args, 247]); }
      catch (e) { clearTimeout(timer); this.pending = null; reject(e); }
    });
  }
  close() {
    this.closed = true; this.input.onmidimessage = null;
    if (this.pending) { const p = this.pending; this.pending = null; clearTimeout(p.timer); p.reject(new Error("Backup connection closed")); }
  }
}
