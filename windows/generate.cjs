const fs = require('node:fs');
const {profiles} = require('../site/firmware/manifest.json');
const assert = require('node:assert/strict');

const images = profiles;
assert.deepEqual(images.map(p => p.key), ['g6n4', 'g6speed']);
for (const {key, file, stream_bytes} of images) {
  assert.equal(file, key + '.b64');
  const data = Buffer.from(fs.readFileSync('../site/firmware/' + file,'utf8'), 'base64');
  assert.equal(data.length, stream_bytes);
  console.log('static const unsigned char img_' + key + '[]={');
  for (let i = 0; i < data.length; i += 32) console.log(data.subarray(i,i+32).join(',') + ',');
  console.log('};');
}
console.log('static const Image profiles[]={');
for (const {key, crc} of images) console.log('{"'+key+'",img_'+key+',sizeof img_'+key+','+crc+'},');
console.log('};');

// The desktop and web readers must request exactly the same device words.
const reader = fs.readFileSync('../site/backup.js','utf8');
const offsets = reader.match(/const D265_WORDS = \[([\s\S]+?)\];/)[1].split(',').map(Number);
assert(offsets.length && offsets.every((v,i)=>Number.isInteger(v) && !(v&1) && v>=0 && v<0x15800 && (!i || offsets[i-1]<v)));
const sha = reader.match(/const D265_SHA256 = "([0-9a-f]{64})"/)[1];
console.log('static const unsigned d265_words[]={'+offsets.join(',')+'};');
console.log('static const unsigned char d265_hash[]={'+Array.from(Buffer.from(sha,'hex')).join(',')+'};');
