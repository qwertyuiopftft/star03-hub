// IC-901 READ_CRC takes exactly one address range. For a two-byte range,
// XMODEM maps the 65,536 inputs one-to-one onto the possible responses.
const Star03Backup = (() => {
  "use strict";
  const SIZE = 0x19000;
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
    if (bytes.length !== SIZE) throw Error("Invalid application size");
    const lines = [];
    function record(address, kind, data) {
      const row = [data.length, (address >> 8) & 255, address & 255, kind, ...data];
      row.push(-row.reduce((a, b) => a + b, 0) & 255);
      lines.push(":" + row.map(n => n.toString(16).padStart(2,"0")).join("").toUpperCase());
    }
    for (let i = 0; i < SIZE; i += 16) {
      const address = 0x1d006000 + i;
      if (!i || !(address & 65535)) record(0,4,[address >>> 24, address >>> 16 & 255]);
      record(address,0,bytes.subarray(i,i+16));
    }
    record(0,1,[]);
    return lines.join("\n") + "\n";
  }

  async function capture({read, reopen, crc16, progress, check, save}) {
    const words = decoder(crc16);
    const checksum = await read(0, SIZE);
    if (await installedHub(read, checksum, words)) return "hub";
    const bytes = new Uint8Array(SIZE);
    let offset = 0, failures = 0;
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
    await reopen();
    await check();
    if (await read(0, SIZE) !== checksum) throw Error("Device CRC changed");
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
  return {capture, store, get, list};
})();
