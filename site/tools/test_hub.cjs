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
const backup=vm.runInNewContext(fs.readFileSync('site/backup.js','utf8')+';Star03Backup',{performance});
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
console.log('Backup HEX, restart, marker and storage failure checks OK');

})().catch(e=>{console.error(e);process.exitCode=1});
