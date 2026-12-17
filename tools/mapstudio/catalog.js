function metadata(project,slot){
 const g=require('./layout')(project),words=['escape','guard','objective','hunter','guaranteed']
 const markers=[],events=[]
 for(const o of g.objects){
  const x=Math.round((o.x-56)*100),z=Math.round((o.z-56)*100),y=require('./layout').cmY(project.rooms[o.i])
  const word=words[-o.id-2]
  if(word&&project.authored)markers.push([word,x,y+1,z,(o.turn*Math.PI/2).toFixed(4),o.i+1].join(' '))
  if(o.id<=-8)events.push([o.id===-12?4+o.turn:-o.id-8,x,y,z,o.i+1])
 }
 for(const d of g.doors)if(d.locked){
  const mid=(d.l+d.r)/2
  events.push([8+d.locked,((d.vertical?d.line:mid)-56)*100,require('./layout').cmY(project.rooms[d.i],d.f),((d.vertical?mid:d.line)-56)*100,d.vertical?1:0])
 }
 return [markers.length?['PerfectRandomSpawns 1','stage 0x'+(159+slot).toString(16),'name Studio',...markers,''].join('\n'):'',events.sort((a,b)=>a[0]-b[0]).map(a=>a.join(' ')).join('\n')]
}
const fs=require('fs'),path=require('path')
module.exports=function catalog(root,preview='preview'){
 const files=path.join(root,'mods/mod_ravine2/files')
 const locations=i=>{
  if(!Number.isInteger(i)||i<1||i>96)throw Error('Choose slot 1 through 96')
  return ['bgdata/bg_grid5.seg','bgdata/bg_grid5_tilesZ','bgdata/bg_grid5_padsZ','Ump_setupgrid5Z','grid5.json','grid5.cfg','grid5.events','grid5.sky','grid5.txt'].map(name=>[path.join(preview,path.basename(name)),path.join(files,name.replace('grid5','studio'+i))])
 }
 const title=i=>{const file=locations(i)[8][1];return fs.existsSync(file)?fs.readFileSync(file,'utf8'):''}
 const list=()=>Array.from({length:96},(_,j)=>title(j+1))
 function change(i,expected,name,project){
  const paths=locations(i)
  if(expected!==title(i))throw Error('Slot changed. Refresh the list.')
  if(name&&(!/^[A-Za-z0-9][A-Za-z0-9 ._'-]{0,23}$/.test(name)||list().some((v,j)=>j+1!==i&&v.toLowerCase()===name.toLowerCase())))throw Error('Use a unique 1–24 character map title starting with a letter or digit')
  const archive=path.join(files,'studio-history',Date.now()+'-'+i)
  const extra=name?metadata(project,i):[]
  const moved=[],written=[]
  fs.mkdirSync(path.join(files,'bgdata'),{recursive:true})
  try{
   for(const [,file] of paths.slice().reverse())if(fs.existsSync(file)){
    fs.mkdirSync(archive,{recursive:true})
    const backup=path.join(archive,path.basename(file))
    fs.renameSync(file,backup);moved.push([file,backup])
   }
   if(name)paths.forEach(([src,dest],index)=>{
    const data=index<4?fs.readFileSync(src):index===4?JSON.stringify(project,null,2):index<7?extra[index-5]:index===7?String(project.sky||0):name
    fs.writeFileSync(dest,data,{flag:'wx'});written.push(dest)
   })
   fs.rmSync(path.join(root,'cache/collisions/stage_'+(159+i).toString(16)+'.bin'),{force:true})
  }catch(e){
   for(const file of written)fs.rmSync(file,{force:true})
   for(const [file,backup] of moved.reverse())fs.renameSync(backup,file)
   throw e
  }
 }
 const history=path.join(files,'studio-history')
 const archives=()=>fs.existsSync(history)?fs.readdirSync(history).filter(v=>/^\d+-\d+$/.test(v)&&fs.existsSync(path.join(history,v,'studio'+v.split('-')[1]+'.json'))).sort().reverse().map(id=>{
  const [time,slot]=id.split('-')
  const file=path.join(history,id,'studio'+slot+'.txt')
  return {id,slot,time:+time,title:fs.existsSync(file)?fs.readFileSync(file,'utf8'):'Archived map'}
 }):[]
 function recover(id){
  if(!archives().some(a=>a.id===id))throw Error('Unknown archive')
  return fs.readFileSync(path.join(history,id,'studio'+id.split('-')[1]+'.json'),'utf8')
 }
 return {change,list,archives,recover,open:i=>fs.readFileSync(locations(i)[4][1],'utf8')}
}

module.exports.metadata=metadata
