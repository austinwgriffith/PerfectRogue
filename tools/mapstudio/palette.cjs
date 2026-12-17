// Decode the project's CI4 swatches locally. Keep original texture bytes out of project JSON.
const fs=require('fs'),zlib=require('zlib')
const source=fs.readFileSync('../../port/include/levelgentex.h','utf8')
const palette=[]
for(const match of source.matchAll(/\/\* 0x[0-9a-f]+ LGTEX_([A-Z0-9_]+): (.*?) \*\/\s+static const unsigned char g_LgTex(\d+)\[\d+\] = \{([^}]+)}/g)){
 const bytes=Buffer.from(match[4].match(/0x[a-f0-9]+/gi).map(Number))
 if(bytes[1]!==10||bytes[35]!==64||bytes[36]!==64)throw Error(match[1])
 const colors=Array.from({length:16},(_,i)=>{
  const c=bytes.readUInt16BE(3+2*i)
  return [c>>11,c>>6&31,c>>1&31].map(v=>v*8+4)
 })
 palette[+match[3]]={name:match[1].replaceAll('_',' '),desc:match[2],colors,data:zlib.inflateRawSync(bytes.subarray(42)).toString('base64')}
}
if(palette.filter(Boolean).length!==160)throw Error('Check level texture table')
module.exports=palette
