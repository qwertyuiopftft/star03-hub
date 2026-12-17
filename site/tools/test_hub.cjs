// Run the actual browser codec against every shipped image, without USB.
const fs = require('node:fs'), assert = require('node:assert/strict'), vm = require('node:vm');
const src = fs.readFileSync('site/app.js','utf8');
const section = (from,to) => src.slice(src.indexOf(from),src.indexOf(to,src.indexOf(from)));
const api = vm.runInNewContext([
  section('  const VENDOR_ID', '  // Vendor firmware'),
  section('  function crc16(', '  async function loadFirmware('),
  section('  function splitRecords(', '  function writeU32LE('),
  section('  function writeU32LE(', '  // ---'),
  'const logLine=()=>{}, t = key => key; ({splitRecords,validateImage,checkChip,crc16,packRecords,encodeFrame,HidTransport})'
].join('\n'), {setTimeout,clearTimeout});
const catalog = require('../firmware/manifest.json').profiles;
const fallback = JSON.parse(src.split('const FALLBACK_PROFILES = ')[1].split(';')[0].replace(/,\s*]/, ']'));
assert.deepEqual(fallback, catalog.map(({key,file,crc,crc_hex})=>({key,file,crc,crc_hex})));
assert.deepEqual(catalog.map(p => p.key), ['g6n4','g6speed']);
assert.deepEqual(fs.readdirSync('site/firmware').filter(f=>f.endsWith('.b64')).sort(),
  catalog.map(p=>p.file).sort());
(async()=>{
for(const p of catalog){
 const data = Buffer.from(fs.readFileSync('site/firmware/'+p.file,'utf8'),'base64');
 const records = api.splitRecords(data);
 api.validateImage(records,p);
 const frames = api.packRecords(records);
 assert.deepEqual(Buffer.concat(frames),data);
 for (const f of frames) assert.ok(api.encodeFrame([3,...f]).length <= 64);
 console.log(p.key,frames.length,'reports');
 data[12]^=1;
 assert.throws(()=>api.validateImage(records,p));
 console.log(p.key,'OK');
}
assert.throws(()=>api.packRecords([new Uint8Array(40).fill(1)]));
let writes = 0;
const link = new api.HidTransport({async sendReport(id, bytes){
 assert.equal(id,0);
 assert.equal(bytes.length,64);
 writes++;
 link.onFrame([3,1]);
 await Promise.resolve();
 if(writes===2) throw new Error('Failed to write the report');
}});
assert.deepEqual(await link.transact(3,[1]),[1]);
await assert.rejects(link.transact(3,[1]),/Failed to write/);
assert.equal(writes,2);
assert.equal(link.pending,null);
const id=Buffer.from('5320a026','hex');
const transport={transact(cmd,query){
 assert.equal(cmd,4);
 const q=Buffer.from(query);
 assert.equal(q.readUInt32LE(4),1);
 const crc=api.crc16([id[q.readUInt32LE(0)-0xbf80f220]]);
 return [crc&255,crc>>8];
}};
await api.checkChip(transport);
for(let i=0;i<4;i++){
 id[i]^=1;
 await assert.rejects(api.checkChip(transport));
 id[i]^=1;
}
console.log('revision check OK');
// The tested bootloader resets after a CRC query. No erase may follow a
// DEVID read on that handle, even if STATUS still replies for a moment.
const noop = () => {};
async function testSessions(fault) {
  const state = {mode: 'runtime'};
  const profile = catalog[1];
  const trace = [];
  let session = 0, confirmed = false, finished = false, backedUp=false;
  const context = {
    ...api, state, linuxFlash:true, ui:{}, $:()=>({}), t:key=>key,
    cancelAutoConnect:noop, resetSuccess:noop, setProgress:noop, setFlashStatus:noop,
    setMode:mode=>{state.mode=mode}, logLine:noop, render:noop, sleep:noop,
    hex:noop, profileDisplay:()=>profile, scheduleSuccessHide:noop,
    SUCCESS_HIDE_PENDING_MS:1, autoConnectKnown:noop, selectedProfile:()=>profile,
    loadFirmware:()=>Buffer.from(fs.readFileSync('site/firmware/'+profile.file,'utf8'),'base64'),
    splitRecords:api.splitRecords, validateImage:api.validateImage,
    closeCurrent(){state.transport=null},
    backupCurrent(){
      assert.equal(session,1);
      if(fault==='storage')throw Error("disk full");
      backedUp=true;
    },
    bootSession(first) {
      session++;
      if(!first)assert(backedUp);
      assert.equal(first,session===1);
      if(!first && fault==='no reboot') throw Error('no runtime');
      state.transport = {
        async transact(cmd,query) {
          trace.push([session,cmd]);
          if (session===1) {
            if (fault==='chip') return [0,0];
            return transport.transact(cmd,query);
          }
          if(cmd===1) return fault==='status' ? [1,3] : [1,2];
          if(cmd===3 && fault==='write') throw Error('USB error');
          if(cmd===4) return fault==='crc' ? [0,0] : [profile.crc&255, profile.crc>>8];
          return [];
        },
        finalize(){finished=true}
      };
    },
    async gesture(label,action) {
      if(fault==='cancel') throw Error('cancelled');
      confirmed=true;
      return action();
    }
  };
  await vm.runInNewContext([
    section('  const VENDOR_ID','  // Vendor firmware'),
    section('  function writeU32LE(', '  // ---'),
    section('  async function statusProbe(', '  async function downloadHex()'),
    'startFlash()'
  ].join('\n'),context);
  const writes=trace.filter(([,op])=>op===3);
  const erases=trace.filter(([,op])=>op===2);
  const canWrite=['ok','crc','write'].includes(fault);
  assert.deepEqual(erases,canWrite?[[2,2]]:[],fault);
  assert.equal(writes.length,canWrite?(fault==='write'?1:3200):0,fault);
  assert.ok(writes.every(([id])=>confirmed && id===2));
  assert.equal(finished,fault==='ok',fault);
  assert.equal(state.mode,fault==='ok'?'done':'error',fault);
}
for(const fault of ['ok','chip','no reboot','storage','cancel','status','write','crc'])
  await testSessions(fault);
console.log('DFU session and failure checks OK');
const backup=vm.runInNewContext(fs.readFileSync('site/backup.js','utf8')+';Star03Backup',{performance,crypto:require('node:crypto').webcrypto});
// Optional local reference for a real-device backup. Never ship the stock HEX.
if (process.env.STAR03_FACTORY_HEX) {
 const hex=fs.readFileSync(process.env.STAR03_FACTORY_HEX,'ascii').replaceAll('\r','');
 const stock=backup.parseHex(hex,api.crc16);
 assert.equal(stock.crc,0xd265);
 const reference=api.validateImage(api.splitRecords(Buffer.from(fs.readFileSync('site/firmware/g6n4.b64','utf8'),'base64')),catalog[0]);
 for (const fault of ['ok','different block','changed before save','different word']) {
   let blocks=0, words=0, whole=0, checks=0, saved=false;
   const source={
     crc16:api.crc16, check:()=>{checks++}, progress:noop, reference:()=>reference,
     reopen:async()=>{ if(checks>6) throw Error('full read'); },
     async read(at,n) {
       const crc=api.crc16(stock.bytes.subarray(at,at+n));
       if(n===2 && ++words===2 && fault==='different word')return crc^1;
       if(n===2048 && ++blocks===3 && fault==='different block')return crc^1;
       if(n===stock.bytes.length && ++whole===2 && fault==='changed before save')return crc^1;
       return crc;
     },
     save(text){assert.equal(text,hex);saved=true}
   };
   if(fault==='ok'){
     await backup.capture(source);
     assert.deepEqual([words,blocks,whole,saved],[62,50,2,true]);
   } else {
     await assert.rejects(backup.capture(source),/full read|Device CRC changed/);
     assert.equal(saved,false);
   }
 }
 console.log('Fast backup, comparison and fallback checks OK');
}
const original=Buffer.alloc(0x19000);
for(let i=0;i<original.length;i++)original[i]=(i*31)^(i>>7);
const crc=api.crc16(original);
let sessions=0, result=null;
const source={
  crc16:api.crc16,
  check:noop,progress:noop,
  read:async(offset,n)=>api.crc16(original.subarray(offset,offset+n)),
  reopen:async()=>{sessions++},
  save:async(text,got)=>{assert.equal(got,crc);result=text;}
};
assert.equal(await backup.capture(source),'saved');
assert.ok(sessions>850);
const records=api.splitRecords(Buffer.from(result.replace(/[:\n]/g,''),'hex'));
api.validateImage(records,{crc});
assert.deepEqual(Buffer.concat(records.filter(r=>r[3]===0).map(r=>r.subarray(4,20))),original);
for (const key of ['g6n4','g6speed']){
 const rs=api.splitRecords(Buffer.from(fs.readFileSync('site/firmware/'+key+'.b64','utf8'),'base64'));
 const bytes=Buffer.concat(rs.filter(r=>r[3]===0).map(r=>r.subarray(4,20)));
 const kind=await backup.capture({...source,read:async(i,n)=>api.crc16(bytes.subarray(i,i+n)),save:()=>assert.fail('Hub is not stock')});
 assert.equal(kind,'hub');
}
for (const fault of ['disconnect','change','CRC','cancel','disk']) {
 let round=0,saved=false;
 await assert.rejects(backup.capture({...source,
   progress:()=>{if(fault==='cancel')throw Error('cancel')},
   reopen:()=>{round++},
   read:async(offset,n)=>{
     if(fault==='disconnect'&&round>1)throw Error('disconnected');
     const value=await source.read(offset,n);
     if(fault==='change'&&round===2 || fault==='CRC' && !round)return value^1;
     return value;
   },
   save:()=>{if(fault==='disk')throw Error('disk full');saved=true}
 }));
 assert(!saved);
}

// ---------------------------------------------------------------------------
// Strict restore parser and restore flow
// ---------------------------------------------------------------------------
function hexLine(address, kind, data) {
  const row = [data.length, (address >> 8) & 255, address & 255, kind, ...data];
  let sum = 0;
  for (const b of row) sum += b;
  row.push((-sum) & 255);
  return ':' + row.map(b => b.toString(16).padStart(2, '0').toUpperCase()).join('');
}
function lineOf(record) {
  return ':' + Array.from(record, b => b.toString(16).padStart(2, '0').toUpperCase()).join('');
}
function imageHex(bytes, opts = {}) {
  const lines = [hexLine(0, 4, [0x1D, 0x00])];
  let i = 0;
  if (opts.longFirst) {
    lines.push(hexLine(0x6000, 0, bytes.subarray(0, 32)));
    i = 32;
  }
  for (; i < bytes.length; i += 16) {
    const address = 0x1d006000 + i;
    if (i && !(address & 65535))
      lines.push(hexLine(0, 4, [(address >>> 24) & 255, (address >>> 16) & 255]));
    lines.push(hexLine(address & 65535, 0, bytes.subarray(i, i + 16)));
  }
  lines.push(hexLine(0, 1, []));
  let text = lines.join(opts.crlf ? '\r\n' : '\n') + (opts.crlf ? '\r\n' : '\n');
  if (opts.lower) text = text.toLowerCase();
  return text;
}
function expectRestoreErr(fn, key, line) {
  let caught = null;
  try { fn(); } catch (err) { caught = err; }
  assert.ok(caught, 'expected ' + key);
  assert.equal(caught.key, key);
  if (line !== undefined) assert.equal(caught.vars && caught.vars.line, line, key + ' line');
}
const sample = Buffer.alloc(0x19000);
for (let i = 0; i < sample.length; i++) sample[i] = ((i * 73) ^ (i >> 5) ^ 0xA5) & 255;
assert(!backup.matchesRevision(sample));
Buffer.from([36,3,...Buffer.from('UG901_BPU1006_V11','utf16le')]).copy(sample,600);
assert(backup.matchesRevision(sample));
const sampleHex = imageHex(sample);
assert.equal(sampleHex.split('\n')[0], ':020000041D00DD');
const sampleParsed = backup.parseHex(sampleHex, api.crc16);
assert.equal(backup.MAX_HEX_BYTES, 1024 * 1024);
assert.equal(sampleParsed.records.length, 6403);
assert.deepEqual(Buffer.from(sampleParsed.bytes), sample);
assert.equal(sampleParsed.crc, api.crc16(sample));
assert.equal(sampleParsed.crcHex, '0x' + api.crc16(sample).toString(16).padStart(4, '0').toUpperCase());
assert.equal(sampleParsed.records.map(lineOf).join('\n') + '\n', sampleHex);
// The captured backup emitted by capture() must parse as a restore image.
const capturedParsed = backup.parseHex(result, api.crc16);
assert.deepEqual(Buffer.from(capturedParsed.bytes), original);
assert.equal(capturedParsed.crc, api.crc16(original));
const variant = backup.parseHex(imageHex(sample, { longFirst: true, crlf: true, lower: true }), api.crc16);
assert.deepEqual(Buffer.from(variant.bytes), sample);
assert.equal(variant.crc, sampleParsed.crc);
assert.equal(variant.records.length, 6403);
assert.equal(variant.records[1][0], 16);
assert.equal(lineOf(variant.records[1]), lineOf(sampleParsed.records[1]));

const crc4 = sampleParsed.crc.toString(16).padStart(4, '0').toUpperCase();
const goodName = `Star03-UG901-${crc4}-2026-12-17T00-00-00-000Z.hex`;
const badName = `Star03-UG901-${(sampleParsed.crc ^ 0xffff).toString(16).padStart(4, '0').toUpperCase()}-2026-12-17.hex`;
assert.equal(backup.filenameCrc(goodName), sampleParsed.crc);
assert.equal(backup.filenameCrc('C:\\Backups\\' + goodName), sampleParsed.crc);
assert.equal(backup.filenameCrc('star03-g6n4.hex'), null);
assert.equal(backup.filenameCrc(''), null);
assert.equal(backup.parseHex(sampleHex, api.crc16, goodName).crc, sampleParsed.crc);
assert.equal(backup.parseHex(sampleHex, api.crc16, '/tmp/custom.hex').crc, sampleParsed.crc);
expectRestoreErr(() => backup.parseHex(sampleHex, api.crc16, badName), 'restore.errCrc');
expectRestoreErr(() => backup.parseHex('', api.crc16), 'restore.errEmpty');
expectRestoreErr(() => backup.parseHex(null, api.crc16), 'restore.errEmpty');
expectRestoreErr(() => backup.parseHex('A'.repeat(backup.MAX_HEX_BYTES + 1), api.crc16), 'restore.errBig');

const lines = sampleHex.trimEnd().split('\n');
const badChar = [...lines]; badChar[3] = ':ZZ' + lines[3].slice(3);
expectRestoreErr(() => backup.parseHex(badChar.join('\n') + '\n', api.crc16), 'restore.errFormat', 4);
const noColon = [...lines]; noColon[2] = ' ' + lines[2].slice(1);
expectRestoreErr(() => backup.parseHex(noColon.join('\n') + '\n', api.crc16), 'restore.errFormat', 3);
const badLen = [...lines]; badLen[3] = ':11' + lines[3].slice(3);
expectRestoreErr(() => backup.parseHex(badLen.join('\n') + '\n', api.crc16), 'restore.errFormat', 4);
const badChecksum = [...lines]; badChecksum[3] = badChecksum[3].slice(0, -1) + (badChecksum[3].endsWith('0') ? '1' : '0');
expectRestoreErr(() => backup.parseHex(badChecksum.join('\n') + '\n', api.crc16), 'restore.errChecksum', 4);
const badType = [...lines]; badType[1] = hexLine(0, 2, []);
expectRestoreErr(() => backup.parseHex(badType.join('\n') + '\n', api.crc16), 'restore.errRecord', 2);
const badHigh = [...lines]; badHigh[0] = hexLine(1, 4, [0x1D, 0]);
expectRestoreErr(() => backup.parseHex(badHigh.join('\n') + '\n', api.crc16), 'restore.errRecord', 1);
const badEof = [...lines]; badEof[badEof.length - 1] = hexLine(1, 1, []);
expectRestoreErr(() => backup.parseHex(badEof.join('\n') + '\n', api.crc16), 'restore.errRecord', badEof.length);
const badAddr = [...lines]; badAddr[3] = hexLine(0x6030, 0, sample.subarray(0x20, 0x30));
expectRestoreErr(() => backup.parseHex(badAddr.join('\n') + '\n', api.crc16), 'restore.errAddress', 4);
const zeroLen = [...lines]; zeroLen[1] = hexLine(0x6000, 0, []);
expectRestoreErr(() => backup.parseHex(zeroLen.join('\n') + '\n', api.crc16), 'restore.errAddress', 2);
const tooBig = [...lines]; tooBig.splice(tooBig.length - 1, 0, hexLine(0xF000, 0, Buffer.alloc(16)));
expectRestoreErr(() => backup.parseHex(tooBig.join('\n') + '\n', api.crc16), 'restore.errAddress', lines.length);
const short = lines.slice(0, -2).concat(lines[lines.length - 1]).join('\n') + '\n';
expectRestoreErr(() => backup.parseHex(short, api.crc16), 'restore.errSize');
expectRestoreErr(() => backup.parseHex(lines.slice(0, -1).join('\n') + '\n', api.crc16), 'restore.errEof');
expectRestoreErr(() => backup.parseHex(sampleHex + hexLine(0, 1, []) + '\n', api.crc16), 'restore.errTrailing');
expectRestoreErr(() => backup.parseHex(sampleHex + '\n', api.crc16), 'restore.errTrailing');
console.log('Strict restore HEX parser checks OK');

const restoreImage = { ...sampleParsed, name: goodName };
const uiState = { restore: null };
const uiLogs = [], uiToasts = [];
let renders = 0;
const ui = vm.runInNewContext([
  section('  async function statusProbe(', '  async function downloadHex()'),
  ';({chooseRestoreText, importRestoreFile})'
].join('\n'), {
  ...api, state: uiState, Star03Backup: backup,
  t: (key, vars) => key + (vars ? ':' + JSON.stringify(vars) : ''),
  logLine: text => uiLogs.push(text),
  toast: (message, isError) => uiToasts.push([message, !!isError]),
  render: () => renders++,
});
assert.equal(ui.chooseRestoreText(imageHex(original), 'wrong-board.hex'), false);
assert.equal(uiState.restore, null);
assert.equal(ui.chooseRestoreText(sampleHex, goodName), true);
assert.equal(uiState.restore.name, goodName);
assert.deepEqual(Buffer.from(uiState.restore.bytes), sample);
assert.equal(uiState.restore.crc, sampleParsed.crc);
assert.equal(uiState.restore.crcHex, sampleParsed.crcHex);
assert.equal(uiState.restore.records.length, 6403);
assert.ok(uiToasts.at(-1)[0].includes('restore.validated'));
assert.ok(renders > 0);
const corruptText = badChecksum.join('\n') + '\n';
const beforeLogs = uiLogs.length, beforeToasts = uiToasts.length, beforeRenders = renders;
assert.equal(ui.chooseRestoreText(corruptText, goodName), false);
assert.equal(uiState.restore, null);
assert.equal(uiToasts.at(-1)[1], true);
assert.ok(uiToasts.at(-1)[0].includes('restore.errChecksum'));
assert.ok(uiLogs.slice(beforeLogs).some(x => x.includes('log.error')));
assert.ok(uiToasts.slice(beforeToasts).length === 1);
assert.ok(renders > beforeRenders);
assert.equal(ui.chooseRestoreText(sampleHex, badName), false);
assert.equal(uiState.restore, null);
assert.ok(uiToasts.at(-1)[0].includes('restore.errCrc'));
assert.equal(await ui.importRestoreFile({ name: goodName, size: backup.MAX_HEX_BYTES + 1, text: async () => assert.fail('must not read') }), false);
assert.equal(uiState.restore, null);
assert.ok(uiToasts.at(-1)[0].includes('restore.errBig'));
assert.equal(await ui.importRestoreFile({ name: 'empty.hex', size: 0, text: async () => '' }), false);
assert.ok(uiToasts.at(-1)[0].includes('restore.errEmpty'));
assert.equal(await ui.importRestoreFile({ name: goodName, size: sampleHex.length, text: async () => sampleHex }), true);
assert.equal(uiState.restore.name, goodName);
assert.deepEqual(Buffer.from(uiState.restore.bytes), sample);
console.log('Restore selection, validation and import checks OK');

const translationBlock = src.slice(src.indexOf('const TRANSLATIONS ='), src.indexOf('function detectLang'));
for (const key of [
  'restore.pick', 'restore.item', 'restore.backup', 'restore.note', 'restore.run',
  'restore.confirm', 'restore.log', 'restore.validated', 'restore.connect',
  'restore.errEmpty', 'restore.errBig', 'restore.errFormat', 'restore.errChecksum',
  'restore.errRecord', 'restore.errAddress', 'restore.errSize', 'restore.errEof',
  'restore.errTrailing', 'restore.errCrc', 'success.body.restoreReady',
  'success.body.restoreReconnecting',
]) assert.equal(translationBlock.split(`"${key}":`).length - 1, 3, key);
console.log('Restore translations OK');

const expectedChunks = api.packRecords(sampleParsed.records).length;
assert.ok(expectedChunks > 3000);
async function runRestoreCase(fault, opts = {}) {
  const state = {
    mode: opts.mode || 'runtime',
    busy: !!opts.busy,
    restore: opts.restore !== undefined ? opts.restore : restoreImage,
    transport: null,
    expectDisconnect: false,
    successInfo: null,
    fwCache: new Map(),
    lastError: '',
  };
  if (opts.tamper === 'crc') state.restore = { ...restoreImage, crc: sampleParsed.crc ^ 1 };
  if (opts.tamper === 'records') {
    const records = sampleParsed.records.map(r => Uint8Array.from(r));
    records[10][5] ^= 0xff;
    state.restore = { ...restoreImage, records };
  }
  const trace = [], logs = [], toasts = [], statuses = [];
  let session = 0, bootCalls = 0, backupCalls = 0, confirmed = false, finished = false;
  let gestureLabel = '', autoConnect = null;
  const transportFor = (id) => ({
    async transact(cmd, query) {
      trace.push([id, cmd, confirmed]);
      if (id === 1) {
        if (fault === 'chip') return [0, 0];
        assert.equal(cmd, 4);
        const q = Buffer.from(query);
        const idBytes = [0x53, 0x20, 0xa0, 0x26];
        const index = q.readUInt32LE(0) - 0xbf80f220;
        if (index < 0 || index > 3 || q.readUInt32LE(4) !== 1) throw Error('unexpected chip query');
        const word = api.crc16([idBytes[index]]);
        return [word & 255, word >> 8];
      }
      if (cmd === 1) return fault === 'status' ? [1, 3] : [1, 2];
      if (cmd === 2) {
        if (!confirmed) throw Error('erase before confirmation');
        return [];
      }
      if (cmd === 3) {
        if (fault === 'write') throw Error('USB error');
        return [];
      }
      if (cmd === 4) {
        if (fault === 'crc') return [0, 0];
        return [sampleParsed.crc & 255, sampleParsed.crc >> 8];
      }
      throw Error('unexpected command ' + cmd);
    },
    async finalize() { finished = true; },
    async close() {},
  });
  const context = {
    ...api, state, linuxFlash: true, ui: {}, $: () => ({ hidden: false }),
    t: (key, vars) => key + (vars ? ':' + JSON.stringify(vars) : ''),
    cancelAutoConnect: () => {}, resetSuccess: () => {},
    setProgress: () => {},
    setFlashStatus: (text, cls = '') => statuses.push([text, cls]),
    setMode: (mode, error = '') => { state.mode = mode; if (error) state.lastError = error; },
    logLine: text => logs.push(text), render: () => {}, sleep: async () => {},
    hex: () => '', profileDisplay: () => ({ name: '' }), scheduleSuccessHide: () => {},
    SUCCESS_HIDE_PENDING_MS: 1,
    autoConnectKnown: options => { autoConnect = options; },
    selectedProfile: () => null,
    loadFirmware: () => { throw Error('not used'); },
    closeCurrent: async () => {
      if (state.transport) {
        const transport = state.transport;
        state.transport = null;
        await transport.close();
      }
    },
    backupCurrent: async (identity) => {
      assert.equal(session, 1, 'backup must run in the first boot session');
      assert.equal(typeof identity, 'object');
      backupCalls++;
      if (fault === 'storage') throw Error('disk full');
    },
    bootSession: async (first, identity) => {
      bootCalls++;
      if (!first) assert.equal(backupCalls, 1, 'second boot session requires backup');
      if (!first && fault === 'no reboot') throw Error('no runtime');
      session++;
      state.transport = transportFor(session);
    },
    gesture: async (label, action) => {
      gestureLabel = label;
      assert.equal(backupCalls, 1, 'confirmation requires completed backup');
      assert.equal(session, 2, 'confirmation requires reboot after backup');
      if (fault === 'cancel') throw Error('cancelled');
      confirmed = true;
      return action();
    },
    toast: (message, isError) => toasts.push([message, !!isError]),
  };
  await vm.runInNewContext([
    section('  const VENDOR_ID', '  // Vendor firmware'),
    section('  function writeU32LE(', '  // ---'),
    section('  async function statusProbe(', '  async function downloadHex()'),
    'startRestore()',
  ].join('\n'), context);
  return { state, trace, logs, toasts, statuses, bootCalls, backupCalls, confirmed, finished, gestureLabel, autoConnect, session };
}
const restoreOk = await runRestoreCase('ok');
assert.equal(restoreOk.state.mode, 'done');
assert.equal(restoreOk.state.busy, false);
assert.equal(restoreOk.state.successInfo.profile, goodName);
assert.equal(restoreOk.state.successInfo.crc, sampleParsed.crcHex);
assert.equal(restoreOk.state.successInfo.ready, false);
assert.equal(restoreOk.state.successInfo.restore, true);
assert.equal(restoreOk.finished, true);
assert.equal(restoreOk.confirmed, true);
assert.equal(restoreOk.backupCalls, 1);
assert.equal(restoreOk.bootCalls, 2);
assert.equal(restoreOk.session, 2);
assert.equal(restoreOk.autoConnect.targetPid, 0x0907);
assert.ok(restoreOk.gestureLabel.includes('restore.confirm'));
assert.ok(restoreOk.gestureLabel.includes(sampleParsed.crcHex));
const okErases = restoreOk.trace.filter(x => x[1] === 2);
const okWrites = restoreOk.trace.filter(x => x[1] === 3);
assert.deepEqual(okErases, [[2, 2, true]]);
assert.equal(okWrites.length, expectedChunks);
assert.ok(okWrites.every(x => x[0] === 2 && x[2] === true));
assert.ok(restoreOk.trace.filter(x => x[0] === 1).every(x => x[1] === 4));
assert.ok(restoreOk.logs.some(x => x.includes('restore.log')));
assert.ok(restoreOk.logs.some(x => x.includes('log.erase')));
assert.equal(restoreOk.statuses.at(-1)[0], 'status.success');
assert.equal(restoreOk.toasts.length, 0);

const restoreChip = await runRestoreCase('chip');
assert.equal(restoreChip.state.mode, 'error');
assert.equal(restoreChip.state.busy, false);
assert.equal(restoreChip.state.successInfo, null);
assert.equal(restoreChip.state.lastError, 'hub.stop');
assert.equal(restoreChip.bootCalls, 1);
assert.equal(restoreChip.backupCalls, 0);
assert.equal(restoreChip.trace.filter(x => x[1] === 2).length, 0);
assert.equal(restoreChip.trace.filter(x => x[1] === 3).length, 0);
assert.equal(restoreChip.finished, false);

const restoreStorage = await runRestoreCase('storage');
assert.equal(restoreStorage.state.mode, 'error');
assert.equal(restoreStorage.state.lastError, 'disk full');
assert.equal(restoreStorage.state.busy, false);
assert.equal(restoreStorage.backupCalls, 1);
assert.equal(restoreStorage.bootCalls, 1);
assert.equal(restoreStorage.trace.filter(x => x[1] === 2).length, 0);
assert.equal(restoreStorage.trace.filter(x => x[1] === 3).length, 0);
assert.equal(restoreStorage.finished, false);

const restoreReboot = await runRestoreCase('no reboot');
assert.equal(restoreReboot.state.mode, 'error');
assert.equal(restoreReboot.state.lastError, 'no runtime');
assert.equal(restoreReboot.backupCalls, 1);
assert.equal(restoreReboot.bootCalls, 2);
assert.equal(restoreReboot.trace.filter(x => x[1] === 2).length, 0);

const restoreCancel = await runRestoreCase('cancel');
assert.equal(restoreCancel.state.mode, 'error');
assert.equal(restoreCancel.state.lastError, 'cancelled');
assert.equal(restoreCancel.backupCalls, 1);
assert.equal(restoreCancel.confirmed, false);
assert.equal(restoreCancel.gestureLabel.includes('restore.confirm'), true);
assert.equal(restoreCancel.trace.filter(x => x[1] === 2).length, 0);
assert.equal(restoreCancel.trace.filter(x => x[1] === 3).length, 0);
assert.equal(restoreCancel.finished, false);
assert.equal(restoreCancel.state.successInfo, null);

const restoreStatus = await runRestoreCase('status');
assert.equal(restoreStatus.state.mode, 'error');
assert.equal(restoreStatus.state.lastError, 'hub.stop');
assert.equal(restoreStatus.trace.filter(x => x[1] === 2).length, 0);
assert.equal(restoreStatus.trace.filter(x => x[1] === 3).length, 0);
assert.equal(restoreStatus.confirmed, true);
assert.equal(restoreStatus.finished, false);

const restoreWrite = await runRestoreCase('write');
assert.equal(restoreWrite.state.mode, 'error');
assert.ok(restoreWrite.state.lastError.includes('USB error'));
assert.equal(restoreWrite.trace.filter(x => x[1] === 2).length, 1);
assert.equal(restoreWrite.trace.filter(x => x[1] === 3).length, 1);
assert.equal(restoreWrite.finished, false);
assert.equal(restoreWrite.state.successInfo, null);

const restoreCrc = await runRestoreCase('crc');
assert.equal(restoreCrc.state.mode, 'error');
assert.ok(restoreCrc.state.lastError.includes('error.crcMismatch'));
assert.equal(restoreCrc.trace.filter(x => x[1] === 2).length, 1);
assert.equal(restoreCrc.trace.filter(x => x[1] === 3).length, expectedChunks);
assert.equal(restoreCrc.finished, false);
assert.equal(restoreCrc.state.successInfo, null);
assert.equal(restoreCrc.backupCalls, 1);

for (const tamper of ['crc', 'records']) {
  const bad = await runRestoreCase('ok', { tamper });
  assert.equal(bad.state.mode, 'error', tamper);
  assert.equal(bad.state.lastError, 'error.firmwareTruncated', tamper);
  assert.equal(bad.bootCalls, 0, tamper);
  assert.equal(bad.backupCalls, 0, tamper);
  assert.equal(bad.trace.length, 0, tamper);
  assert.equal(bad.confirmed, false, tamper);
}
const restoreDfu = await runRestoreCase('ok', { mode: 'dfu' });
assert.equal(restoreDfu.state.mode, 'dfu');
assert.equal(restoreDfu.bootCalls, 0);
assert.equal(restoreDfu.trace.length, 0);
assert.deepEqual(restoreDfu.toasts, [['restore.connect', false]]);
const restoreEmpty = await runRestoreCase('ok', { mode: 'empty' });
assert.equal(restoreEmpty.state.mode, 'empty');
assert.equal(restoreEmpty.bootCalls, 0);
assert.deepEqual(restoreEmpty.toasts, [['restore.connect', false]]);
const restoreBusy = await runRestoreCase('ok', { busy: true });
assert.equal(restoreBusy.state.mode, 'runtime');
assert.equal(restoreBusy.state.busy, true);
assert.equal(restoreBusy.bootCalls, 0);
assert.equal(restoreBusy.toasts.length, 0);
const restoreNone = await runRestoreCase('ok', { restore: null });
assert.equal(restoreNone.state.mode, 'runtime');
assert.equal(restoreNone.bootCalls, 0);
assert.equal(restoreNone.toasts.length, 0);
console.log('Restore flow, backup-before-erase, confirmation and rejection checks OK');

console.log('Backup HEX, restart, marker and storage failure checks OK');

})().catch(e=>{console.error(e);process.exitCode=1});
