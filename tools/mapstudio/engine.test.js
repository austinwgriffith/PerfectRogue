const fs=require('fs'),cp=require('child_process'),assert=require('assert')
const {launch}=require('./engine')
process.chdir(__dirname)
async function test(mode){
 let child,logPath
 try{
  await launch(mode,(exe,args,options)=>{
   logPath=options.cwd+'/pd.log'
   fs.writeFileSync(logPath,'')
   child=cp.spawn(exe,[...args,'--no-sound'],{...options,windowsHide:true})
   return child
  },project)
  await assert.rejects(launch(mode),/Close the current/)
  const stop=Date.now()+18000
  while(Date.now()<stop){
   await new Promise(r=>setTimeout(r,350))
   const log=fs.readFileSync(logPath,'utf8')
   assert.equal(child.exitCode,null,mode+' exited unexpectedly')
   const line=log.split(/\r?\n/).find(l=>mode==='walk'?l.includes('Map Studio walk: frame 300'):l.includes('randomizer: stage 0xe4'))
   if(!line)continue
   console.log(mode,line)
   if(mode==='walk'){
    if(camera)assert.match(line,/player 0 459 -100/)
    assert.match(line,/0 NPCs, 0 objectives.*room [1-9]/)
    assert(!/civilian: spawned|randomizer: objective/.test(log))
   }else{
    assert.match(line,/[1-9]\d* guards.*[1-9]\d* objectives/)
   }
   if(mode==='walk'&&process.argv.includes('--restart')){
    let next
    const {restart}=require('./engine')
    const original=cp.spawn
    cp.spawn=(exe,args,options)=>next=original(exe,[...args,'--no-sound'],{...options,windowsHide:true})
    try{
     assert.equal(await restart(project,()=>{}),'Preview restarted')
     assert.notEqual(next.pid,child.pid)
    }finally{cp.spawn=original;if(next)next.kill()}
   }
   return
  }
  throw Error(mode+' timed out')
 }finally{if(child&&child.exitCode===null)child.kill()}
}
const project=process.argv.includes('--blowdown')?require('./arena').blowdown():process.argv.includes('--nightline')?require('./arena').nightline():process.argv.includes('--velvet3')?require('./arena').velvetThree():process.argv.includes('--velvet2')?require('./arena').velvetTwo():process.argv.includes('--velvet')?require('./arena').velvet():process.argv.includes('--lastcall')?require('./lastcall')():process.argv.includes('--workshop')?require('./arena').workshop(true):require('./Relay.json')
const camera=process.argv.includes('--camera')?{x:56,y:3,z:55,a:0,i:0}:null
const input=require('./layout')(project,camera).input
fs.mkdirSync('preview',{recursive:true})
cp.execFileSync(process.cwd()+'/builder.exe',[],{cwd:'preview',input,windowsHide:true})
test('walk').then(()=>test('play')).catch(e=>{console.error(e);process.exitCode=1})
