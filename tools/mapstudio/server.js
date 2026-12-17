const fs=require('fs'),cp=require('child_process'),path=require('path')
// Reload validation code so the server uses the same version as the editor.
function layout(...args){
 for(const name of ['./layout','./detail'])delete require.cache[require.resolve(name)]
 return require('./layout')(...args)
}
process.chdir(__dirname)
const origin='http://127.0.0.1:43884', files='../../../mods/mod_ravine2/files'
const names=['bg_grid5.seg','bg_grid5_tilesZ','bg_grid5_padsZ','Ump_setupgrid5Z']
const catalog=require('./catalog')('../../..')
const target=n=>path.join(files,n.startsWith('bg')?'bgdata':'',n)
const read=p=>fs.readFileSync(p,'utf8').replace(/^\uFEFF/,'')
function build(project,camera){
 const {errors,input}=layout(project,camera)
 if(errors.length)throw Error(errors[0])
 fs.mkdirSync('preview',{recursive:true})
 const r=cp.spawnSync(path.resolve('builder.exe'),[],{cwd:'preview',input,encoding:'utf8',timeout:15000})
 if(r.status!==0)throw Error(r.stdout||r.stderr||'Native build failed. Check the layout or run compile.cmd.')
 if(!camera)fs.writeFileSync('preview/'+names[0],require('./bundle.cjs').attach(names.map(n=>fs.readFileSync('preview/'+n)),project))
 return r.stdout
}
function swap(restore){
 if(!restore&&!fs.existsSync('original')){
  fs.mkdirSync('backup-tmp',{recursive:true})
  for(const n of names)fs.copyFileSync(target(n),'backup-tmp/'+n)
  fs.renameSync('backup-tmp','original')
 }
 const before=names.map(n=>fs.readFileSync(target(n)))
 const after=names.map(n=>fs.readFileSync((restore?'original/':'preview/')+n))
 try{names.forEach((n,i)=>fs.writeFileSync(target(n),after[i]))}
 catch(e){names.forEach((n,i)=>fs.writeFileSync(target(n),before[i]));throw e}
 return restore?'Original Grid 5 restored':'Installed as Grid 5'
}
if(process.argv.includes('--check')){console.log(build(JSON.parse(read('draft.json'))));process.exit()}
require('http').createServer(async(req,res)=>{
 res.setHeader('Cache-Control','no-store')
 try{
  if('http://'+req.headers.host!==origin)throw Error('Local access only')
  const route=req.url.slice(1)
  if(req.method==='GET'){
   if(/^probe[0-9]{1,2}\.bmp$/.test(route)){
    res.setHeader('Content-Type','image/bmp')
    return res.end(fs.readFileSync('preview/engine-probe/source/test-results/stageshots/'+route))
   }
   if(route==='ai-enabled')return res.end(JSON.stringify(!!process.env.OPENAI_API_KEY))
   if(route==='native-list')return res.end(JSON.stringify(require('./bundle.cjs').installed()))
   if(route==='palette')return res.end(JSON.stringify(require('./palette.cjs')))
   if(route==='archives')return res.end(JSON.stringify(catalog.archives()))
   if(/^archive-\d+-\d+$/.test(route))return res.end(catalog.recover(route.slice(8)))
   if(route==='catalog')return res.end(JSON.stringify(catalog.list()))
   if(/^map-[0-9]+$/.test(route))return res.end(catalog.open(+route.slice(4)))
   if(['','layout.js','native-ui.js','detail.js','tools.js','app.js','walk.js','io.js','arena.js','draft.json'].includes(route)){
    res.setHeader('Content-Type',route===''?'text/html; charset=utf-8':route.endsWith('.js')?'text/javascript; charset=utf-8':'application/json')
    return res.end(read(route||'index.html'))
   }
   res.writeHead(404);return res.end()
  }
  if(req.method!=='POST'||req.headers.origin!==origin||req.headers['content-type']!=='application/json')throw Error('Invalid request')
  let data=''
  req.setEncoding('utf8')
  for await(const part of req){data+=part;if(data.length>(route.startsWith('native-')?24000000:2000000))throw Error('Project too large')}
  if(route.startsWith('native-'))return await require('./bundle.cjs').serve(route,JSON.parse(data),res)
  const {project,base,note,slot,expected,title,camera,restart,corpseLimit}=JSON.parse(data)
  if(route==='restore')return res.end(swap(true))
  layout(project)
  const old=read('draft.json')
  if(old!==base)throw Error('Draft changed on disk. Download your edits before reloading.')
  if(route==='export'){
   build(project)
   return res.end(require('./bundle.cjs').bundle('studio69',names.map(name=>fs.readFileSync('preview/'+name)),project))
  }
  if(route==='propose'){
   const proposal=await require('./assistant.cjs')(project,note)
   build(proposal)
   return res.end(JSON.stringify(proposal))
  }
  if(route==='probe'){
   build(project)
   return res.end(JSON.stringify(await require('./engine').probe(project)))
  }
  if(route==='audit'){
   build(project)
   return res.end(JSON.stringify(require('./audit')(project,layout(project),'preview')))
  }
  if(route==='publish'||route==='retire'){
   if(route==='publish'){if(!title)throw Error('Enter a title');build(project)}
   catalog.change(slot,expected,route==='publish'?title:'',project)
   return res.end(route==='publish'?'Published '+title+' • Restart PerfectRogue-Studio.exe':'Map archived')
  }
  if(route==='engine-walk'||route==='engine-play'){
   build(project,route==='engine-walk'?camera:null)
   const status=await require('./engine').launch(route==='engine-walk'?'walk':'play',undefined,project,corpseLimit)
   return res.end(status)
  }
  if(route==='save'){
   fs.mkdirSync('history',{recursive:true})
   fs.writeFileSync('history/'+Date.now()+'.json',old)
   const next=JSON.stringify(project,null,2)
   fs.writeFileSync('draft.tmp',next)
   fs.renameSync('draft.tmp','draft.json')
   if(restart){
    try{res.setHeader('X-Preview',await require('./engine').restart(project,build))}
    catch(e){res.setHeader('X-Preview',encodeURIComponent(e.message.slice(0,240)))}
   }
   return res.end(next)
  }
  if(route==='request'){
   fs.writeFileSync('request.json',JSON.stringify({note,project},null,2))
   return res.end('Request saved. Tell Claude or Codex “Apply my Map Studio request”.')
  }
  if(route==='build'||route==='install'){
   const msg=build(project)
   return res.end(route==='install'?swap(false):msg)
  }
  throw Error('Unknown action')
 }catch(e){res.writeHead(400);res.end(e.message)}
}).listen(43884,'127.0.0.1',()=>console.log(origin))


