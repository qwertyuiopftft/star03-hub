#!/bin/bash
set -eu
cd "$(dirname "$0")"
mkdir -p ../../build/winusb
(cd ../.. && node tools/test_hub.cjs)
node <<'JS' > ../../build/winusb/images.h
const fs=require('fs'),dir='../../site/firmware/';
const p=require(dir+'manifest.json').profiles;
for(const x of p){
const data=Buffer.from(fs.readFileSync(dir+x.file,'utf8'),'base64');
console.log('static const unsigned char img_'+x.key+'[]={');
for(let i=0;i<data.length;i+=32)console.log(data.subarray(i,i+32).join(',')+',');
console.log('};');
}
console.log('static const Image profiles[]={');
for(const x of p)console.log('{"'+x.key+'",img_'+x.key+',sizeof img_'+x.key+','+x.crc+'},');
console.log('};');
JS
out=../../build/winusb
cc -O2 -Wall -Wextra -I"$out" test.c -o "$out/test"
"$out/test"
zig cc -target x86_64-windows-gnu -Os -s -I"$out" main.c -o "$out/star03-winusb.exe" -lwinusb -lsetupapi -lhid -lole32 -ladvapi32
