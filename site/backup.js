// IC-901 READ_CRC takes exactly one address range. For a two-byte range,
// XMODEM maps the 65,536 inputs one-to-one onto the possible responses.
const Star03Backup = (() => {
  "use strict";
  const SIZE = 0x19000;
  const HEX_BASE = 0x1d006000;
  const MAX_HEX_BYTES = 1024 * 1024;
  function restoreError(key, vars) {
    const err = Error(key);
    err.key = key;
    if (vars) err.vars = vars;
    return err;
  }
  function nibble(code) {
    if (code >= 48 && code <= 57) return code - 48;
    if (code >= 65 && code <= 70) return code - 55;
    if (code >= 97 && code <= 102) return code - 87;
    return -1;
  }
  function filenameCrc(name) {
    if (!name) return null;
    const base = String(name).split(/[\\/]/).pop();
    const match = /^star03-ug901-([0-9a-f]{4})(?:-|\.)/i.exec(base);
    return match ? parseInt(match[1], 16) : null;
  }
  // Strict Intel HEX backup parser. It accepts only a full 100 KiB application
  // image at 0x1D006000, with lower- or uppercase records and contiguous
  // coverage. Records are re-emitted in the canonical 16-byte layout used for
  // DFU writes.
  function parseHex(text, crc16, filename) {
    if (typeof text !== "string" || !text.length)
      throw restoreError("restore.errEmpty");
    if (text.length > MAX_HEX_BYTES)
      throw restoreError("restore.errBig");
    const lines = text.split("\n");
    if (lines.length && lines[lines.length - 1] === "") lines.pop();
    if (!lines.length) throw restoreError("restore.errEmpty");
    const image = new Uint8Array(SIZE);
    let high = 0, pos = 0, eof = false;
    for (let n = 0; n < lines.length; n++) {
      let line = lines[n];
      if (line.endsWith("\r")) line = line.slice(0, -1);
      const lineNo = n + 1;
      if (eof) throw restoreError("restore.errTrailing");
      if (!line.length || line[0] !== ":" || ((line.length - 1) & 1))
        throw restoreError("restore.errFormat", { line: lineNo });
      const count = (line.length - 1) / 2;
      if (count < 5) throw restoreError("restore.errFormat", { line: lineNo });
      const record = new Uint8Array(count);
      for (let i = 0; i < count; i++) {
        const hi = nibble(line.charCodeAt(1 + i * 2));
        const lo = nibble(line.charCodeAt(2 + i * 2));
        if (hi < 0 || lo < 0)
          throw restoreError("restore.errFormat", { line: lineNo });
        record[i] = hi * 16 + lo;
      }
      if (record[0] + 5 !== count)
        throw restoreError("restore.errFormat", { line: lineNo });
      let sum = 0;
      for (let i = 0; i < count; i++) sum = (sum + record[i]) & 255;
      if (sum) throw restoreError("restore.errChecksum", { line: lineNo });
      const addr = record[1] * 256 + record[2];
      const type = record[3];
      if (type === 4) {
        if (record[0] !== 2 || addr !== 0)
          throw restoreError("restore.errRecord", { line: lineNo });
        high = (record[4] * 256 + record[5]) * 65536;
      } else if (type === 0) {
        const len = record[0];
        if (!len || high + addr !== HEX_BASE + pos || pos + len > SIZE)
          throw restoreError("restore.errAddress", { line: lineNo });
        image.set(record.subarray(4, 4 + len), pos);
        pos += len;
      } else if (type === 1) {
        if (record[0] !== 0 || addr !== 0)
          throw restoreError("restore.errRecord", { line: lineNo });
        if (pos !== SIZE) throw restoreError("restore.errSize");
        eof = true;
      } else {
        throw restoreError("restore.errRecord", { line: lineNo });
      }
    }
    if (!eof) throw restoreError("restore.errEof");
    if (pos !== SIZE) throw restoreError("restore.errSize");
    const crc = crc16(image);
    const crcHex = "0x" + crc.toString(16).padStart(4, "0").toUpperCase();
    const named = filenameCrc(filename);
    if (named !== null && named !== crc)
      throw restoreError("restore.errCrc", { crc: crcHex });
    return { records: canonicalRecords(image), bytes: image, crc, crcHex };
  }
  function makeRecord(address, kind, data) {
    const row = new Uint8Array(5 + data.length);
    row[0] = data.length;
    row[1] = (address >> 8) & 255;
    row[2] = address & 255;
    row[3] = kind;
    row.set(data, 4);
    let sum = 0;
    for (let i = 0; i < 4 + data.length; i++) sum += row[i];
    row[4 + data.length] = -sum & 255;
    return row;
  }
  function canonicalRecords(bytes) {
    if (bytes.length !== SIZE) throw Error("Invalid application size");
    const records = [];
    for (let i = 0; i < SIZE; i += 16) {
      const address = HEX_BASE + i;
      if (!i || !(address & 65535)) {
        const high = (address >>> 16) & 65535;
        records.push(makeRecord(0, 4, Uint8Array.of(high >> 8, high & 255)));
      }
      records.push(makeRecord(address & 65535, 0, bytes.subarray(i, i + 16)));
    }
    records.push(makeRecord(0, 1, new Uint8Array(0)));
    return records;
  }
  function recordLine(record) {
    let line = ":";
    for (const b of record) line += b.toString(16).padStart(2, "0").toUpperCase();
    return line;
  }
  function decoder(crc16) {
    const words = new Uint16Array(65536);
    const pair = new Uint8Array(2);
    for (let i = 0; i < words.length; i++) {
      pair[0] = i;
      pair[1] = i >> 8;
      words[crc16(pair)] = i;
    }
    return words;
  }

  async function installedHub(read, checksum, words) {
    const marker = checksum === 0x4bac ? [0x176ac, "g6n4_xy_four"] :
                   checksum === 0xe4a6 ? [0x171a8, "g6speed_fast_no_probe"] : null;
    if (!marker) return false;
    const start = marker[0] + "STAR03-OSU-CFW-v0.4.0:".length;
    const tag = marker[1] + "\0";
    for (let i = 0; i < marker[1].length; i += 2) {
      const value = words[await read(start + i, 2)];
      if ((value & 255) !== tag.charCodeAt(i) || (value >> 8) !== tag.charCodeAt(i + 1)) return false;
    }
    return true;
  }

  function toHex(bytes) {
    return canonicalRecords(bytes).map(recordLine).join("\n") + "\n";
  }

  // Offset list only. g6n4 supplies unchanged bytes. All changed words come
  // from this tablet. Windows imports the same map at build time.
  const D265_WORDS = [0x1938, 0x193a, 0x193c, 0x193e, 0x1a08, 0x1a0a, 0x1a0c, 0x1a0e, 0x1ad8,
    0x1adc, 0x1ade, 0x1ae0, 0x1ae2, 0x1ae4, 0x1ae6, 0x1bf4, 0x1c54, 0x491c,
    0x5614, 0x5616, 0x5618, 0x561a, 0x561c, 0x561e, 0x5624, 0x5626, 0x5dd4,
    0xb7f4, 0xb818, 0xb824, 0xb830, 0xb888, 0xb8e0, 0xb8e2, 0xb974, 0xb9ac,
    0xbab0, 0xbad4, 0xbae0, 0xbaec, 0xbb44, 0xbb94, 0xbb96, 0xbc6c, 0xbca4,
    0xbd08, 0xbd64, 0xbdc8, 0xbe18, 0xbe20, 0xbe28, 0xbe30, 0xbe32, 0xbe34,
    0xbe36, 0xc2a0, 0xc2c0, 0xc348, 0xc368, 0xf848, 0x1237a, 0x12392];
  const D265_SHA256 = "3ba3b03b669f33f66dbcb7a17b1ac819a3361469609c4252fa3dc38b1d7a55d9";
  const BLOCK = 2048;

  async function copyKnown(io, words, data, firstDeadline) {
    const {read, reopen, check, crc16, progress, reference} = io;
    data.set(await reference());
    data.fill(255, 0x15800, 0x176d8);
    const total = D265_WORDS.length + SIZE / BLOCK;
    let step = 0, stalled = 0, initial = true;
    while (step < total) {
      progress(step / total);
      // Reuse the already checked connection while its reset timer allows.
      let deadline = firstDeadline, budget = 32;
      if (!initial || performance.now() >= firstDeadline) {
        await reopen();
        deadline = performance.now() + 125;
        budget = 48;
        await check();
      }
      initial = false;
      const begin = step;
      while (step < total && step-begin < budget && performance.now() < deadline) {
        const pair = step < D265_WORDS.length;
        const at = pair ? D265_WORDS[step] : (step-D265_WORDS.length)*BLOCK;
        let result;
        try { result = await read(at, pair ? 2 : BLOCK); }
        catch (err) {
          if (!["InvalidStateError","NetworkError"].includes(err.name)) throw err;
          break;
        }
        if (pair) {
          const word = words[result];
          data[at] = word & 255;
          data[at+1] = word >>> 8;
        } else if (crc16(data.subarray(at, at + BLOCK)) !== result) return false;
        step++;
      }
      if (step > begin) stalled = 0;
      else if (++stalled > 2) throw Error("No backup data received");
    }
    // The last checked session still has time for one full-area CRC.
    if (await read(0, SIZE) !== 0xd265) throw Error("Device CRC changed");
    const digest = new Uint8Array(await crypto.subtle.digest("SHA-256",data));
    return Array.from(digest, x=>x.toString(16).padStart(2,"0")).join("") === D265_SHA256;
  }

  function matchesRevision(bytes) {
    const id = "UG901_BPU1006_V11";
    for (let i=0; i+36<=bytes.length; i++) {
      if (bytes[i] !== 36 || bytes[i+1] !== 3) continue;
      let j=0;
      while (j<id.length && bytes[i+2+j*2] === id.charCodeAt(j) && bytes[i+3+j*2] === 0) j++;
      if (j===id.length) return true;
    }
    return false;
  }

  async function capture(io) {
    const {read, reopen, crc16, progress, check, save} = io;
    const words = decoder(crc16);
    const firstDeadline = performance.now() + 96;
    const checksum = await read(0, SIZE);
    if (await installedHub(read, checksum, words)) return "hub";
    const bytes = new Uint8Array(SIZE);
    const fast = checksum === 0xd265 && io.reference && await copyKnown(io, words, bytes, firstDeadline);
    let offset = fast ? SIZE : 0, failures = 0;
    while (offset < SIZE) {
      progress(offset / SIZE);
      await reopen();
      const deadline = performance.now() + 125;
      await check();
      if (offset && words[await read(offset-2,2)] !== (bytes[offset-2] | bytes[offset-1] << 8))
        throw Error("Backup interrupted: device data changed");
      const start = offset;
      while (offset < SIZE && offset - start < 120 && performance.now() < deadline) {
        let crc;
        try { crc = await read(offset, 2); }
        catch (err) {
          if (err.name !== "NetworkError" && err.name !== "InvalidStateError") throw err;
          break; // The bootloader can restart in the middle of a read.
        }
        const word = words[crc];
        bytes[offset++] = word & 255;
        bytes[offset++] = word >>> 8;
      }
      if (offset !== start) failures = 0;
      else if (++failures > 2) throw Error("No backup data received");
    }
    progress(1);
    if (crc16(bytes) !== checksum) throw Error("Backup CRC mismatch");
    if (!fast) {
      await reopen();
      await check();
      if (await read(0, SIZE) !== checksum) throw Error("Device CRC changed");
    }
    await save(toHex(bytes),checksum);
    return "saved";
  }

  // Keep an origin-local copy even when the browser blocks an automatic download.
  function dbRequest(mode, operation) {
    return new Promise((resolve,reject) => {
      const open = indexedDB.open("Star03-Backups", 1);
      open.onupgradeneeded = () => open.result.createObjectStore("images");
      open.onerror = () => reject(open.error);
      open.onblocked = () => reject(Error("Backup storage unavailable"));
      open.onsuccess = () => {
        const db = open.result;
        try {
          const tx = db.transaction("images",mode,{durability:"strict"});
          const req = operation(tx.objectStore("images"));
          tx.oncomplete = () => resolve(req.result);
          tx.onabort = () => reject(tx.error || Error("Backup storage unavailable"));
        } catch (err) { reject(err); }
        finally { db.close(); }
      };
    });
  }
  const list = () => dbRequest("readonly", s => s.getAllKeys());
  const get = key => dbRequest("readonly", s => s.get(key));
  async function store(text, checksum) {
    const id = checksum.toString(16).toUpperCase().padStart(4,"0");
    const name = "Star03-UG901-" + id + "-" + new Date().toISOString().replace(/[:.]/g,"-") + ".hex";
    await dbRequest("readwrite", s => s.add(text,name));
    if (await get(name) !== text) throw Error("Backup readback failed");
    return name;
  }
  return {matchesRevision, capture, store, get, list, parseHex, filenameCrc, MAX_HEX_BYTES};
})();
