const assert=require('assert/strict'),fs=require('fs'),cp=require('child_process'),path=require('path')
const {names,decode}=require('./records.cjs')
const {installed,readSet,attach,bundle}=require('./bundle.cjs')
const layout=require('./layout'),convert=require('./convert.cjs')
const dir=fs.mkdtempSync(path.join(require('os').tmpdir(),'studio-native-'))
function build(p){
 const g=layout(p);assert.deepEqual(g.errors,[])
 cp.execFileSync(path.resolve('builder.exe'),{cwd:dir,input:g.input})
 return names.map(n=>fs.readFileSync(path.join(dir,n)))
}
let count=0
for(const id of installed()){
 const {files}=readSet({id})
 const native=decode(files)
 assert.deepEqual(native.files,files)
 assert.deepEqual(readSet({archive:bundle(id,files).toString('base64')}).files,files)
 if(id==='grid5'){
  const converted=convert(id,native.rows)
  assert.equal(layout(converted).doors.length,native.rows.filter(r=>r.type==='Portal').length)
  assert(converted.rooms.some(r=>r.kind===5))
  build(converted)
 }
 count++
}
const p=require('./arena').workshop(true)
for(const r of p.rooms){
 r.elevation=[-1.25,3.33,8.15][r.level||0]
 if(r.kind>=1&&r.kind<=6)r.upper=[3.33,8.15][r.level||0]
}
p.rooms.at(-1).clearance=4.37
const files=build(p),a=decode(files)
const portals=a.rows.filter(r=>r.type==='Portal')
assert(portals.some(r=>r.v.Y1===-125))
assert(portals.some(r=>r.v.Y1===815))
assert.equal(a.rows.filter(r=>r.type==='Room').at(-1).v['Max Y'],1252)
assert.deepEqual(require('./audit')(p,layout(p),dir).missing,[])
const restored=readSet({archive:bundle('sample',files,p).toString('base64')})
assert.deepEqual(restored.project,p)
assert.deepEqual(restored.files,files)
const uploads=Object.fromEntries(names.map((n,i)=>[n,(i?files[i]:attach(files,p)).toString('base64')]))
assert.deepEqual(readSet({uploads}).project,p)
const edits={}
for(const [type,key] of [['Collision','X1'],['Pad','Z1'],['Vertex','Y1'],['Light','Colour'],['Material','Texture'],['Portal','Z2'],['Spawn','Pad']]){
 const row=a.rows.find(r=>r.type===type)
 edits[row.id]={[key]:row.v[key]+(key==='Colour'?-1:1)}
}
const changed=decode(files,edits).files,b=decode(changed)
for(const [index,patch] of Object.entries(edits))for(const key in patch)assert.equal(b.rows[index].v[key],patch[key])
assert.throws(()=>decode(files,{[portals[0].id]:{To:9999}}))
assert.throws(()=>decode([files[0].subarray(0,80),...files.slice(1)]))
uploads[names[1]]=changed[1].toString('base64')
assert.equal(readSet({uploads}).project,null)
console.log(count+' installed maps, four-file source recovery, native edits, bounds and negative elevations passed')
if(process.argv.includes('--engine')){
 const patched=decode(files,{[a.rows.find(r=>r.type==='Vertex').id]:{R:150}}).files
 names.forEach((n,i)=>fs.writeFileSync('preview/'+n,i?patched[i]:attach(patched,p)))
 require('./engine').probe(p).then(x=>{
  console.log(x.nav,x.shots.length+' views')
  assert.deepEqual(x.shots.filter(s=>s.warn),[])
 })
}
