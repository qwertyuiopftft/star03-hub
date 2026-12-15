const fs = require('node:fs');
const {profiles} = require('../../site/firmware/manifest.json');
const assert = require('node:assert/strict');

// Keep the native image table stable. The UI displays the website order.
const order = ['p8', 'g6speed', 'p9', 'p12', 'v10', 'stock', 'g6n4', 'g5'];
const images = order.map(key => profiles.find(p => p.key === key));
assert.deepEqual(profiles.map(p => p.key), [6,1,7,0,2,3,4,5].map(i => order[i]));
for (const {key, file, stream_bytes} of images) {
  const data = Buffer.from(fs.readFileSync('../../site/firmware/' + file,'utf8'), 'base64');
  assert.equal(data.length, stream_bytes);
  console.log('static const unsigned char img_' + key + '[]={');
  for (let i = 0; i < data.length; i += 32) console.log(data.subarray(i,i+32).join(',') + ',');
  console.log('};');
}
console.log('static const Image profiles[]={');
for (const {key, crc} of images) console.log('{"'+key+'",img_'+key+',sizeof img_'+key+','+crc+'},');
console.log('};');
