// Run the actual browser codec against every shipped image, without USB.
const fs = require('node:fs'), assert = require('node:assert/strict'), vm = require('node:vm');
const src = fs.readFileSync('site/app.js','utf8');
const section = (from,to) => src.slice(src.indexOf(from),src.indexOf(to,src.indexOf(from)));
const api = vm.runInNewContext([
  section('  const VENDOR_ID', '  // The resident'),
  section('  function crc16(', '  function encodeFrame('),
  section('  function splitRecords(', '  function packRecords('),
  section('  function writeU32LE(', '  // ---'),
  'const logLine=()=>{}, t = key => key; ({splitRecords,validateImage,checkChip,crc16})'
].join('\n'));
const catalog = require('../site/firmware/manifest.json').profiles;
const fallback = JSON.parse(src.split('const FALLBACK_PROFILES = ')[1].split(';')[0].replace(/,\s*]/, ']'));
assert.deepEqual(fallback, catalog.map(({key,file,crc,crc_hex})=>({key,file,crc,crc_hex})));
assert.equal(catalog[0].key, 'g6n4');
(async()=>{
for(const p of catalog){
 const data = Buffer.from(fs.readFileSync('site/firmware/'+p.file,'utf8'),'base64');
 const records = api.splitRecords(data);
 api.validateImage(records,p);
 data[12]^=1;
 assert.throws(()=>api.validateImage(records,p));
 console.log(p.key,'OK');
}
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
