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
const catalog = require('../site/firmware/manifest.json').profiles;
const fallback = JSON.parse(src.split('const FALLBACK_PROFILES = ')[1].split(';')[0].replace(/,\s*]/, ']'));
assert.deepEqual(fallback, catalog.map(({key,file,crc,crc_hex})=>({key,file,crc,crc_hex})));
assert.equal(catalog[0].key, 'g6n4');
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
})().catch(e=>{console.error(e);process.exitCode=1});
