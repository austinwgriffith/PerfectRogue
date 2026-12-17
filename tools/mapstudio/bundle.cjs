const fs=require('fs'),z=require('zlib')
const {paths,names,decode}=require('./records.cjs')
const root='../../../mods/mod_ravine2/files/'
const installed=()=>fs.readdirSync(root).filter(n=>/^Ump_setup[\w-]+Z$/.test(n)).map(n=>n.slice(9,-1)).filter(id=>paths(id).every(n=>fs.existsSync(root+n)))
// Store entries without further compression. Native data already includes RZIP streams.
function zip(entries){
 const local=[],central=[]
 let offset=0,size=0
 for(const [file,data] of entries){
  const name=Buffer.from(file),h=Buffer.alloc(30),c=Buffer.alloc(46)
  h.writeUInt32LE(0x04034b50);h.writeUInt16LE(20,4);h.writeUInt16LE(33,12)
  h.writeUInt32LE(z.crc32(data),14);h.writeUInt32LE(data.length,18);h.writeUInt32LE(data.length,22);h.writeUInt16LE(name.length,26)
  c.writeUInt32LE(0x02014b50);c.writeUInt16LE(20,4);h.copy(c,6,4,30);c.writeUInt32LE(offset,42)
  local.push(h,name,data);central.push(c,name)
  offset+=30+name.length+data.length;size+=46+name.length
 }
 const tail=Buffer.alloc(22);tail.writeUInt32LE(0x06054b50)
 tail.writeUInt16LE(entries.length,8);tail.writeUInt16LE(entries.length,10)
 tail.writeUInt32LE(size,12);tail.writeUInt32LE(offset,16)
 return Buffer.concat([...local,...central,tail])
}
function unzip(buf){
 const out={}
 for(let i=0;buf.readUInt32LE(i)===0x04034b50;){
  if(buf.readUInt16LE(i+8)||buf.readUInt16LE(i+6)&9)throw Error('Extract this ZIP and choose the four native files')
  const len=buf.readUInt16LE(i+26),name=buf.toString('utf8',i+30,i+30+len).split('/').pop()
  const start=i+30+len+buf.readUInt16LE(i+28),end=start+buf.readUInt32LE(i+18),data=buf.subarray(start,end)
  if(end>buf.length||z.crc32(data)!==buf.readUInt32LE(i+14))throw Error('Damaged map archive')
  if(Object.hasOwn(out,name))throw Error('Duplicate map file')
  if(/^[\w.-]+$/.test(name))out[name]=data
  i=end
 }
 return out
}
// The engine reads only the three declared BG sections. Bind source to all
// four native files so a modified set never silently opens obsolete source.
const tag=Buffer.from('PDSTUDIO1')
function digest(files){
 const hash=require('crypto').createHash('sha256')
 for(const file of files)hash.update(file)
 return hash.digest()
}
function attach(files,project){
 const payload=z.deflateRawSync(Buffer.from(JSON.stringify(project)))
 const length=Buffer.alloc(4);length.writeUInt32BE(payload.length)
 return Buffer.concat([files[0],payload,digest(files),length,tag])
}
function detach(files){
 const bg=files[0],at=bg.length-tag.length-4
 if(at<32||!bg.subarray(at+4).equals(tag))return
 const start=at-32-bg.readUInt32BE(at)
 if(start<12+bg.readUInt32BE(4))return
 files[0]=bg.subarray(0,start)
 if(!digest(files).equals(bg.subarray(at-32,at)))return null
 return JSON.parse(z.inflateRawSync(bg.subarray(start,at-32),{maxOutputLength:2000000}))
}
function bundle(id,files,project,extras={}){
 if(project&&!files[0].subarray(-tag.length).equals(tag))files=[attach(files,project),...files.slice(1)]
 const entries=paths(id).map((name,i)=>[name,files[i]])
 if(project){
  const [cfg,events]=require('./catalog').metadata(project,Number(/^studio(\d+)$/.exec(id)?.[1])||69)
  for(const [ext,text] of Object.entries({json:JSON.stringify(project),cfg,events,sky:String(project.sky||0),txt:project.name||'Studio map'}))entries.push([id+'.'+ext,Buffer.from(text)])
 }
 for(const [ext,buf] of Object.entries(extras)){
  const name=id+'.'+ext,entry=entries.find(e=>e[0]===name)
  if(entry)entry[1]=buf;else entries.push([name,buf])
 }
 return zip(entries)
}
function readSet({id,uploads,archive}){
 let src
 if(archive)src=unzip(Buffer.from(archive,'base64'))
 else if(uploads)src=Object.fromEntries(Object.entries(uploads).map(([k,v])=>[k,Buffer.from(v,'base64')]))
 if(src)id=Object.keys(src).find(n=>/^bg_[\w-]+\.seg$/.test(n))?.slice(3,-4)
 if(!id||!src&&!installed().includes(id))throw Error('Choose a matching BG, tiles, pads and setup set')
 const files=paths(id).map(n=>src?src[n.split('/').pop()]:fs.readFileSync(root+n))
 if(files.some(f=>!f))throw Error('Missing files for '+id+'. Include the matching Ump_setup file from the parent folder.')
 const json=src?src[id+'.json']:fs.existsSync(root+id+'.json')&&fs.readFileSync(root+id+'.json')
 const extras={}
 for(const ext of ['events','cfg','sky','txt']){
  const name=id+'.'+ext
  const side=src?src[name]:fs.existsSync(root+name)&&fs.readFileSync(root+name)
  if(side)extras[ext]=side
 }
 const embedded=detach(files)
 return {id,files,extras,project:embedded!==undefined?embedded:json?JSON.parse(json.toString('utf8').replace(/^\uFEFF/,'')):null}
}
async function serve(route,body,res){
 const {id,files,project,extras}=readSet(body)
 const version=digest([...files,...Object.values(extras),Buffer.from(JSON.stringify(project))]).toString('hex')
 if(route!=='native-open'&&body.version!==version)throw Error('Source changed. Reopen the native files first.')
 const {rows,n,files:out}=decode(files,body.edits)
 if(route==='native-plan')return res.end(JSON.stringify(require('./convert.cjs')(id,rows)))
 if(route==='native-open')return res.end(JSON.stringify({id,version,rows,n,project}))
 if(route==='native-export'){
  const modified=Object.keys(body.edits||{}).length>0
  if(modified&&project){
   const [cfg,events]=require('./catalog').metadata(project,Number(/^studio(\d+)$/.exec(id)?.[1])||69)
   for(const [ext,text] of Object.entries({cfg,events,sky:String(project.sky||0),txt:project.name||'Studio map'}))extras[ext]??=Buffer.from(text)
  }
  return res.end(bundle(id,out,modified?null:project,extras))
 }
 if(['native-walk','native-play'].includes(route)){
  fs.mkdirSync('preview',{recursive:true})
  names.forEach((name,i)=>fs.writeFileSync('preview/'+name,out[i]))
  return res.end(await require('./engine').launch(route.slice(7),undefined,project))
 }
 throw Error('Invalid native action')
}
module.exports={attach,detach,installed,bundle,readSet,serve}
