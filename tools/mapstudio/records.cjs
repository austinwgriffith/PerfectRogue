// Native layouts from the Perfect Rogue writer. Keep unknown bytes and record order.
const fs=require('fs'),z=require('zlib')
const names=['bg_grid5.seg','bg_grid5_tilesZ','bg_grid5_padsZ','Ump_setupgrid5Z']
const paths=id=>names.map((s,i)=>(i<3?'bgdata/':'')+s.replace('grid5',id))
function check(ok,why='Unsupported or truncated native map'){if(!ok)throw Error(why)}
function unpack(b){
 check(b[0]===17&&b[1]===115,'Expected a native RZIP file')
 const raw=z.inflateRawSync(b.subarray(5),{maxOutputLength:8388608})
 check(raw.length===b.readUIntBE(2,3))
 return raw
}
function pack(b){
 const h=Buffer.from([17,115,0,0,0]);h.writeUIntBE(b.length,2,3)
 return Buffer.concat([h,z.deflateRawSync(b,{level:0})])
}
function decode(files,edits={}){
 const [bg,t,p,s]=files.map((b,i)=>i?unpack(b):Buffer.from(b))
 const rows=[],pads=[],changed=new Set()
 const n=t.readUInt32BE()-1,N=p.readUInt32BE(),inf=bg.readUInt32BE()
 check(n>0&&n<=512&&N<=16000&&inf===bg.readUInt32BE(8)&&bg.readUInt32BE(16)===0xf000018,'Requires an uncompressed Perfect Rogue layout BG and its matching tiles')
 const ptr=o=>bg.readUInt32BE(o)-0xf000000+12
 const table=ptr(16)
 check(ptr(table+20)===inf+12&&ptr(table+20*(n+1))===12+bg.readUInt32BE(4),'BG and collision room counts differ')
 let row,b
 function add(buf,type,room){
  check(rows.length<150000&&room>=0&&room<=n)
  b=buf;row={id:rows.length,type,room,v:{}}
  rows.push(row);return row
 }
 function field(label,at,fmt='UInt16BE',lo=0,hi=65535,shift=0){
  let value=b['read'+fmt](at)+shift
  const patch=edits[row.id]
  if(patch&&Object.hasOwn(patch,label)){
   value=patch[label]
   check(Number.isFinite(value)&&value>=lo+shift&&value<=hi+shift&&(fmt==='FloatBE'||Number.isInteger(value-shift)),'Invalid '+label+' in '+row.type+' '+row.id)
   b['write'+fmt](value-shift,at);changed.add(b)
  }
  row.v[label]=value
  return value
 }
 const signed=(k,o,d)=>field(k,o,'Int16BE',-32768,32767,d)
 const float=(k,o)=>field(k,o,'FloatBE',-65535,65535)
 const byte=(k,o)=>field(k,o,'UInt8',0,255)
 const word=(k,o)=>field(k,o,'UInt32BE',0,4294967295)
 function points(at,count,fp=false,centre=[0,0,0]){
  for(let j=0;j<count;j++)for(let c=0;c<3;c++){
   const k='XYZ'[c]+(j+1),off=at+(3*j+c)*(fp?4:2)
   if(fp)float(k,off);else signed(k,off,centre[c])
  }
 }
 let s2=12+bg.readUInt32BE(4),s3=s2+4+bg.readUInt16BE(s2+2)
 check(bg.readUInt16BE(s3+2)>=15*n&&s3+4+15*n<=bg.length)
 for(let r=1;r<=n;r++){
  const at=table+20*r,base=ptr(at),end=ptr(at+20),v=ptr(base),col=ptr(base+4),dl=ptr(base+32)
  check(base>=inf+12&&base<v&&v<=col&&col<=dl&&dl<end&&end<=s2&&(col-v)%12===0,'Unsupported room mesh '+r)
  add(bg,'Room',r)
  const centre=['X','Y','Z'].map((k,i)=>float(k+'1',at+4+i*4))
  byte('Minimum brightness',at+16);byte('Maximum brightness',at+17)
  const bounds=s3+4+12*(r-1)
  for(let i=0;i<6;i++)signed((i<3?'Min ':'Max ')+'XYZ'[i%3],bounds+i*2,centre[i%3])
  for(let o=v,j=col;o<col;o+=12,j+=4){
   add(bg,'Vertex',r);points(o,1,false,centre)
   signed('U',o+8);signed('V',o+10)
   if(j+4<=dl)for(let c=0;c<4;c++)byte('RGBA'[c],j+c)
  }
  for(let o=dl;o+8<=end;o+=8){
   if(bg[o]===0xb8)break
   if(bg[o]===0xc0){add(bg,'Material',r);field('Texture',o+6,'UInt16BE',0,4095)}
  }
  for(let o=t.readUInt32BE(4+r*4),last=t.readUInt32BE(8+r*4);o<last;){
   const count=t[o+1]
   check(t[o]===0&&count>=3&&count<=15&&o+14+6*count<=last&&last<=t.length,'Unsupported collision in room '+r)
   add(t,'Collision',r);field('Flags',o+2);field('Surface',o+4);field('Colour',o+12);points(o+14,count)
   if(edits[row.id])for(let c=0;c<3;c++){
    const vals=Array.from({length:count},(_,i)=>row.v['XYZ'[c]+(i+1)])
    t[o+6+c]=vals.indexOf(Math.min(...vals));t[o+9+c]=vals.indexOf(Math.max(...vals))
   }
   o+=14+6*count
  }
 }
 for(let o=ptr(28);o+34<=ptr(24);o+=34){
  add(bg,'Light',bg.readUInt16BE(o));field('Colour',o+2);points(o+10,4)
 }
 const portal=ptr(20)
 let groups=portal
 while(bg.readUInt16BE(groups)){groups+=8;check(groups<12+inf)}
 groups+=8
 for(let o=portal;o<groups-8&&bg.readUInt16BE(o);o+=8){
  add(bg,'Portal',bg.readUInt16BE(o+2))
  field('From',o+2,'UInt16BE',1,n);field('To',o+4,'UInt16BE',1,n);byte('Flags',o+6)
  const count=bg[groups];check(count>=3&&count<=16)
  points(groups+4,count,true);groups+=4+12*count
 }
 for(let i=0;i<N;i++){
  const o=p.readUInt16BE(20+2*i),hdr=p.readUInt32BE(o),flags=hdr>>>14
  const end=i+1<N?p.readUInt16BE(22+2*i):p.readUInt32BE(8)
  check(o>=20+2*N&&end<=p.length&&o+12<=end)
  pads.push(add(p,'Pad',(hdr>>>4)&1023));row.index=i
  points(o+4,1,!(flags&1))
  let at=o+(flags&1?12:16)
  for(const [k,mask] of [['Up',14],['Look',224]])if(!(flags&mask)){
   for(let j=0;j<3;j++)float(k+' '+'XYZ'[j],at+4*j)
   at+=12
  }
  if(flags&512)for(let j=0;j<6;j++)float(['Min X','Max X','Min Y','Max Y','Min Z','Max Z'][j],end-24+j*4)
 }
 const pad=(o)=>field('Pad',o,'UInt16BE',0,N-1)
 for(let o=s.readUInt32BE(12);o<s.readUInt32BE(16)&&s.readUInt32BE(o)===0;o+=12){
  add(s,'Spawn',pads[s.readUInt32BE(o+4)]?.room||0);pad(o+6)
 }
 const types={1:['Door',55],3:['Prop',23],42:['Glass',24],48:['Lift',37],19:['Lift link',5]}
 for(let o=s.readUInt32BE(16);o<s.readUInt32BE(20)&&s[o+3]!==52;){
  const id=s[o+3];check(types[id],'Unsupported setup type '+id+' at '+o)
  const [name,len]=types[id]
  add(s,name,id===19?0:pads[s.readUInt16BE(o+6)]?.room||0)
  if(id!==19){
   field('Scale',o);field('Model',o+4);pad(o+6)
  }
  for(let j=id===19?1:2;j<len;j++)word(j===2&&id!==19?'Flags':'Word '+j,o+j*4)
  o+=len*4
 }
 return {rows,n,files:[bg,t,p,s].map((b,i)=>!changed.has(b)?files[i]:i?pack(b):b)}
}
module.exports={decode,names,paths,unpack,pack}
