const fs=require('fs'),path=require('path'),cp=require('child_process')
const game=path.resolve(__dirname,'../../..')
const preview=path.join(__dirname,'preview')
const walkExe=path.join(preview,'walk-build','walk.exe')
const active=new Map()
let lastPlayLimit=30
function stage(mode,project,limit=lastPlayLimit){
 if(!['walk','play','probe'].includes(mode))throw Error('Unknown engine mode')
 if(mode==='walk'&&!fs.existsSync(walkExe)){
  cp.execFileSync(process.execPath,[path.join(__dirname,'build-walk.cjs')],{windowsHide:true,timeout:120000})
 }
 const dir=path.join(preview,'engine-'+mode)
 const dest=path.join(dir,'mods/mod_ravine2/files')
 for(const folder of [dest+'/bgdata',dir+'/data'])fs.mkdirSync(folder,{recursive:true})
 // Copy the executable first. Windows refuses to replace a running preview.
 const exe=dir+'/pd.x86_64.exe'
 try{fs.copyFileSync(mode!=='play'?walkExe:game+'/PerfectRogue-Studio.exe',exe)}
 catch(e){if(['EPERM','EBUSY','EACCES'].includes(e.code))throw Error('Close the previous Engine '+mode+' window first.');throw e}
 for(const name of ['libgcc_s_seh-1.dll','libwinpthread-1.dll','SDL2.dll','zlib1.dll','data/pd.ntsc-final.z64']){
  const src=path.join(game,name),dst=path.join(dir,name)
  if(!fs.existsSync(dst)||fs.statSync(dst).size!==fs.statSync(src).size||fs.statSync(dst).mtimeMs<fs.statSync(src).mtimeMs)fs.copyFileSync(src,dst)
 }
 for(const n of ['bg_grid5.seg','bg_grid5_tilesZ','bg_grid5_padsZ','Ump_setupgrid5Z'])
  fs.copyFileSync(path.join(preview,n),path.join(dest,n.startsWith('bg')?'bgdata':'',n))
 {
  const [cfg,events]=mode==='play'&&project?require('./catalog').metadata(project,69):['','']
  for(const name of ['bgdata/bg_grid5.seg','bgdata/bg_grid5_tilesZ','bgdata/bg_grid5_padsZ','Ump_setupgrid5Z']){
   fs.copyFileSync(dest+'/'+name,dest+'/'+name.replace('grid5','studio69'))
  }
  fs.writeFileSync(dest+'/studio69.cfg',cfg)
  fs.writeFileSync(dest+'/studio69.events',events)
  fs.writeFileSync(dest+'/studio69.sky',String(project?.sky||0))
  fs.writeFileSync(dest+'/studio69.txt','Studio Preview')
 }
 // Both custom maps reuse stage E4, so its cached collision data may be stale.
 const cache=path.join(dir,'cache/collisions/stage_e4.bin')
 if(fs.existsSync(cache))fs.unlinkSync(cache)
 const models=path.join(game,'mods/CustomModels')
 if(fs.existsSync(models))fs.cpSync(models,path.join(dir,'mods/CustomModels'),{
  recursive:true,preserveTimestamps:true,
  filter:(src,dst)=>{
   const stat=fs.lstatSync(src)
   if(stat.isSymbolicLink())return false
   if(stat.isDirectory()||!fs.existsSync(dst))return true
   const existing=fs.statSync(dst)
   return existing.size!==stat.size||Math.abs(existing.mtimeMs-stat.mtimeMs)>1
  }
 })
 let ini=fs.readFileSync(game+'/pd.ini','utf8')
  .replace(/^DefaultFullscreen=.*$/mi,'DefaultFullscreen=0')
  .replace(/^DefaultWidth=.*$/mi,'DefaultWidth=1280')
  .replace(/^DefaultHeight=.*$/mi,'DefaultHeight=720')
 if(mode==='play'&&limit!==-1){
  if(!Number.isInteger(limit)||limit<1||limit>256)throw Error('Invalid visible body limit')
  if(/^RagdollMaxDrawnCorpses=/mi.test(ini))ini=ini.replace(/^RagdollMaxDrawnCorpses=.*$/mi,'RagdollMaxDrawnCorpses='+limit)
  else ini=ini.replace(/^\[Ragdoll\]\s*$/mi,'[Ragdoll]\nRagdollMaxDrawnCorpses='+limit)
 }
 fs.writeFileSync(dir+'/pd.ini',ini)
 return {dir,exe,args:['--log','--skip-intro','--boot-stage','0xe4']}
}
async function launch(mode,spawn=cp.spawn,project,limit=lastPlayLimit){
 if(mode==='play')lastPlayLimit=limit??30
 const title=mode==='walk'?'Engine Walk':'Engine Play'
 if(active.has(mode))throw Error('Close the current '+title+' window before relaunching.')
 const {dir,exe,args}=stage(mode,project,limit)
 fs.rmSync(dir+'/studio.reload',{force:true})
 args.push('--studio-preview')
 const child=spawn(exe,args,{cwd:dir,stdio:'ignore',detached:true})
 active.set(mode,child)
 const release=()=>{if(active.get(mode)===child)active.delete(mode)}
 child.once('exit',release)
 child.once('error',release)
 await new Promise((resolve,reject)=>{
  const timer=setTimeout(resolve,1000)
  child.once('error',err=>{clearTimeout(timer);reject(err)})
  child.once('exit',code=>{clearTimeout(timer);reject(Error(title+' closed during startup ('+code+'). Check preview/engine-'+mode+'/pd.log'))})
 })
 child.unref()
 return title+' launched. Close the game window to finish.'
}
async function restart(project,rebuild){
 const modes=Array.from(active.keys())
 if(!modes.length)return ''
 rebuild(project)
 for(const mode of modes){
  const child=active.get(mode)
  if(!child)continue
  const file=preview+'/engine-'+mode+'/studio.reload'
  try{
   await new Promise((ok,no)=>{
    const t=setTimeout(()=>no(Error('Preview is paused or busy. Close it to reload.')),9000)
    child.once('exit',()=>{clearTimeout(t);ok()})
    fs.writeFileSync(file,'restart')
   })
  }finally{fs.rmSync(file,{force:true})}
  rebuild(project)
  await launch(mode,cp.spawn,project)
 }
 return 'Preview restarted'
}
module.exports={launch,restart}

let probing=false
module.exports.probe=async project=>{
 if(probing)throw Error('Inspection in progress')
 probing=true
 try{
  const {dir,exe,args}=stage('probe',project)
  const layout=require('./layout')(project)
  const shots=[]
  for(const [i,r] of project.rooms.entries()){
   if(r.kind>=1&&r.kind<=6||r.kind>=8)continue
   const door=layout.doors.find(d=>d.i===i||d.j===i)
   const cx=r.x+r.w/2,cz=r.z+r.d/2
   let x=cx,z=cz,best=Infinity
   for(let a=r.x+.6;a<r.x+r.w-.4;a+=.8)for(let b=r.z+.6;b<r.z+r.d-.4;b+=.8){
    const d=Math.hypot(a-cx,b-cz)
    if(d>=best||layout.objects.some(o=>o.i===i&&o.id>=-1&&Math.abs(a-o.x)<o.hx+.4&&Math.abs(b-o.z)<o.hz+.4))continue
    if(layout.shapes.some(s=>s.i===i&&s.bottom<2&&s.points.some(p=>p[0]<=a)&&s.points.some(p=>p[0]>=a)&&s.points.some(p=>p[1]<=b)&&s.points.some(p=>p[1]>=b)))continue
    best=d;x=a;z=b
   }
   let yaw=180
   if(door){
    const mid=(door.l+door.r)/2
    yaw=Math.round(Math.atan2(x-(door.vertical?door.line:mid),(door.vertical?mid:door.line)-z)*180/Math.PI+360)%360
   }
   for(const turn of [0,180])shots.push({i,name:'probe'+shots.length,pose:[Math.round(100*(x-56)),require('./layout').cmY(r),Math.round(100*(z-56)),(yaw+turn)%360,0]})
  }
  const dest=dir+'/source/test-results/stageshots/'
  fs.mkdirSync(dest,{recursive:true})
  for(const shot of shots)fs.rmSync(dest+shot.name+'.bmp',{force:true})
  fs.writeFileSync(dir+'/probe.txt',shots.map(s=>[...s.pose,s.name].join(' ')).join('\n')+'\n')
  await new Promise((ok,no)=>cp.execFile(exe,[...args,'--no-sound','--stage-shots','probe.txt'],{cwd:dir,windowsHide:true,timeout:120000,maxBuffer:16*1024*1024},err=>err?no(Error('Inspection stopped. See preview/engine-probe/pd.log')):ok()))
  const log=fs.readFileSync(dir+'/pd.log','utf8')
  if(!log.includes('stage-shots passed '+shots.length+' failed 0'))throw Error('Some views failed to load')
  return {shots:shots.map(s=>{
   const buf=fs.readFileSync(dest+s.name+'.bmp')
   const from=buf.readUInt32LE(10)
   let min=255,max=0
   for(let j=from;j<buf.length;j+=93){min=Math.min(min,buf[j]);max=Math.max(max,buf[j])}
   const actual=log.split('\n').find(l=>l.includes('stage shots: '+s.name+' at '))
   return {name:s.name,room:project.rooms[s.i].name,warn:max-min<12||!actual?.trim().endsWith('room '+(s.i+1)+')')}
  }),nav:log.split('\n').find(l=>l.includes('alarm: stage')&&l.includes('waypoints'))||''}
 }finally{probing=false}
}
