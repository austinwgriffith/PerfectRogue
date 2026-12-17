const fs=require('fs'),path=require('path'),assert=require('assert'),cp=require('child_process')
async function test(){
 const port=String(44000+process.pid%15000)
 const root=fs.mkdtempSync(path.join(require('os').tmpdir(),'studio-')),dir=path.join(root,'source/tools/mapstudio'),files=path.join(root,'mods/mod_ravine2/files')
 fs.mkdirSync(dir,{recursive:true});fs.mkdirSync(files+'/bgdata',{recursive:true})
 for(let n of ['convert.cjs','native-ui.js','records.cjs','bundle.cjs','audit.js','catalog.js','detail.js','tools.js','walk.js','io.js','arena.js','app.js','server.js','layout.js','index.html','draft.json','builder.exe'])fs.copyFileSync(path.join(__dirname,n),path.join(dir,n))
 const paths=['bgdata/bg_grid5.seg','bgdata/bg_grid5_tilesZ','bgdata/bg_grid5_padsZ','Ump_setupgrid5Z'].map(n=>files+'/'+n)
 for(let n of paths)fs.writeFileSync(n,'original')
 fs.writeFileSync(dir+'/server.js',fs.readFileSync(dir+'/server.js','utf8').replaceAll('43884',port))
 fs.writeFileSync(dir+'/palette.cjs','module.exports='+JSON.stringify(require('./palette.cjs')))
 fs.writeFileSync(dir+'/engine.js',"exports.launch=async mode=>'started '+mode")
 const server=cp.spawn(process.execPath,['server.js'],{cwd:dir,windowsHide:true})
 let browser
 try{
  await new Promise((ok,no)=>{server.once('exit',()=>no(Error('Port busy')));server.stdout.once('data',ok)})
  const url="http://127.0.0.1:"+port
  const html=await (await fetch(url)).text()
  for(const [,src] of html.matchAll(/script src="([^"]+)"/g))assert.equal((await fetch(url+'/'+src)).status,200,src)
  const base=await (await fetch(url+"/draft.json")).text(),project=JSON.parse(base)
  async function send(action){
   const res=await fetch(url+"/"+action,{method:"POST",headers:{Origin:url,"Content-Type":"application/json"},body:JSON.stringify({base,project,note:"test"})})
   const message=await res.text()
   assert(res.ok,message)
   console.log(message.slice(0,55))
  }
  await require('./native-controls.cjs')(url,base,project)
  assert(html.includes('Load Relay'))
  assert(!html.includes('Engine view'))
  for(const mode of ['walk','play']){
   assert(html.includes('id="engine-'+mode+'"'))
   const res=await fetch(url+'/engine-'+mode,{method:'POST',headers:{Origin:url,'Content-Type':'application/json'},body:JSON.stringify({base,project:require('./Relay.json')})})
   assert.equal(await res.text(),'started '+mode)
  }
  const lastCall=require('./arena').lastCall()
  const playLastCall=await fetch(url+'/engine-play',{method:'POST',headers:{Origin:url,'Content-Type':'application/json'},body:JSON.stringify({base,project:lastCall})})
  const playMessage=await playLastCall.text()
  assert.equal(playMessage,'started play')
  console.log('Last Call Engine Play HTTP request passed')
  const layout=require('./layout')
  const mission=require('./arena').workshop(true)
  const links=structuredClone(mission)
  links.rooms[0].edges={'Bridge hall/Lower foyer/0':{mode:1,locked:3}}
  assert(layout(links).errors.some(e=>e.includes('switch 2')))
  links.rooms[0].props.push([8,10,-12,1])
  assert.deepStrictEqual(layout(links).errors,[])
  const prior=process.env.OPENAI_API_KEY
  try{
   process.env.OPENAI_API_KEY='test-only'
   const proposed=await require('./assistant.cjs')(mission,{text:'Add a lamp'},async()=>({ok:true,json:async()=>({output:[{content:[{type:'output_text',text:JSON.stringify(mission)}]}]})}))
   assert.deepStrictEqual(proposed,mission)
  }finally{if(prior)process.env.OPENAI_API_KEY=prior;else delete process.env.OPENAI_API_KEY}
  async function post(route,extra={}){
   const r=await fetch(url+'/'+route,{method:'POST',headers:{Origin:url,'Content-Type':'application/json'},body:JSON.stringify({base,project:mission,...extra})})
   const t=await r.text();assert(r.ok,t);return t
  }
  const get=async route=>(await fetch(url+'/'+route)).json()
  assert.equal((await get('palette')).length,160)
  assert.equal((await get('catalog')).length,96)
  await post('publish',{slot:96,expected:'',title:'QA'})
  assert.deepStrictEqual(await get('map-96'),mission)
  assert.deepStrictEqual(JSON.parse(await post('audit')).missing,[])
  await post('retire',{slot:96,expected:'QA'})
  assert.deepStrictEqual(await get('archive-'+(await get('archives'))[0].id),mission)
  for(const n of paths)assert.equal(fs.readFileSync(n,'utf8'),'original')
  console.log('Publish, reopen, audit and archive passed')
  const relay=JSON.parse(fs.readFileSync(path.join(__dirname,'Relay.json')))
  const response=await fetch(url+'/build',{method:'POST',headers:{Origin:url,'Content-Type':'application/json'},body:JSON.stringify({base,project:relay})})
  const result=await response.text()
  assert.match(result,/Verified 24 rooms, 34 openings/)
  console.log('Relay:',result)
  // Relay's stacked doors overlap only in the middle. Check the exported
  // collision faces at both ends so neither floor inherits the other door.
  const tiles=require('zlib').inflateRawSync(fs.readFileSync(dir+'/preview/bg_grid5_tilesZ').subarray(5))
  const walls=[]
  for(let i=tiles.readUInt32BE(4);i<tiles.length && tiles[i+1];){
   const count=tiles[i+1]
   const pts=Array.from({length:count},(_,j)=>[0,2,4].map(k=>tiles.readInt16BE(i+14+6*j+k)))
   if(pts.every(p=>p[0]===100))walls.push(pts)
   i+=14+6*count
  }
  const blocked=(y,z)=>walls.some(face=>face.some(p=>p[1]<y)&&face.some(p=>p[1]>y)
   &&face.some(p=>p[2]<z)&&face.some(p=>p[2]>z))
  assert.deepStrictEqual([300,450,600].map(z=>blocked(100,z)),[false,false,true])
  assert.deepStrictEqual([300,450,600].map(z=>blocked(500,z)),[true,false,false])
  const demo=require('./arena')()
  for(let style=0;style<8;style++){
   const result=await fetch(url+'/build',{method:'POST',headers:{Origin:url,'Content-Type':'application/json'},body:JSON.stringify({base,project:{...demo,style}})})
   assert.match(await result.text(),/Verified 18 rooms/)
  }
  console.log('Eight arena styles passed')
  const recovered=layout.recoverPlan(tiles.buffer.slice(tiles.byteOffset,tiles.byteOffset+tiles.length))
  assert.equal(recovered.rooms.length,relay.rooms.length)
  const workshop=require('./arena').workshop()
  const checkWorkshop=async()=>await (await fetch(url+'/build',{method:'POST',headers:{Origin:url,'Content-Type':'application/json'},body:JSON.stringify({base,project:workshop})})).text()
  assert.match(await checkWorkshop(),/Verified 8 rooms, 8 openings/)
  const exportFile=n=>fs.readFileSync(dir+'/preview/bg_grid5'+n)
  const stairs=exportFile('.seg'),collision=exportFile('_tilesZ')
  workshop.rooms[2].flight=1
  assert.match(await checkWorkshop(),/Verified 8 rooms/)
  assert(!stairs.equals(exportFile('.seg')))
  assert(collision.equals(exportFile('_tilesZ')))
  workshop.rooms[0].solids[0].base=300
  assert(layout(workshop).errors.length)
  console.log('Workshop geometry, stairs and collision checks passed')
  const bad=structuredClone(demo)
  bad.rooms[13].kind=4
  bad.rooms[10].z-=2
  assert(layout(bad).errors.length)
  assert(layout({...demo,rooms:demo.rooms.filter(r=>r.kind!==5&&!rampKind(r))}).errors.length)
  function rampKind(r){return r.kind>=1&&r.kind<=4}
  await send("request")
  await send("install")
  for(let n of paths)assert(fs.statSync(n).size>10)
  await send("restore")
  for(let n of paths)assert.equal(fs.readFileSync(n,"utf8"),"original")
  await send("save")
  if(!process.argv.includes("--browser"))return
  const {chromium}=require("playwright")
  browser=await chromium.launchPersistentContext(path.join(dir,'browser'),{channel:'msedge',timeout:12000,headless:true,args:['--disable-crashpad','--enable-unsafe-swiftshader','--use-angle=swiftshader']})
  let page=browser.pages()[0]||await browser.newPage(),errors=[]
  page.setDefaultTimeout(5000)
  page.on('pageerror',e=>{console.log(e);errors.push(e)})
  page.on('dialog',d=>d.accept())
  await page.goto(url)
  const wait=s=>page.locator('#msg').filter({hasText:s}).waitFor()
  await wait('6 rooms')
  await page.waitForFunction(()=>document.querySelectorAll('#swatches button').length===160)
  await page.click('#lastcall');await wait('Last Call loaded')
  assert.equal(await page.locator('#rooms option').count(),23)
  await page.click('#undo');await wait('6 rooms')
  await page.click('#workshop');await wait('10 rooms')
  await page.click('#audit');await page.locator('#results').filter({hasText:'0 missing'}).waitFor()
  await page.click('#swatches button:first-child')
  await page.click('#paint')
  await page.click('#fly');await page.waitForFunction(()=>!document.querySelector('#scene').hidden)
  await page.waitForTimeout(200)
  assert.equal(await page.evaluate(()=>gl.getError()),0)
  await page.screenshot({path:path.resolve(__dirname,'preview/studio-browser.png')})
  await page.click('#plan');await page.click('#undo');await page.click('#undo');await wait('6 rooms')
  await page.click('#walk');await page.keyboard.down('w');await page.waitForTimeout(200);await page.keyboard.up('w')
  await page.click('#plan');await page.click('#add');await wait('7 rooms');await page.click('#undo');await wait('6 rooms')
  await page.click('#save');await wait('Saved draft')
  await page.fill('#note','test');await page.click('#request');await wait('Request saved')
  let draft=JSON.parse(fs.readFileSync(dir+'/draft.json'));draft.rooms[0].name='Hall'
  fs.writeFileSync(dir+'/draft.json',JSON.stringify(draft))
  await page.waitForFunction(()=>document.querySelector('#fields input').value==='Hall')
  for(let i=0;i<4;i++){
   await page.selectOption('#style',{index:i});await page.click('#build');await wait('Verified')
  }
  await page.click('#save');await wait('Saved draft')
  await page.click('#install');await wait('Installed')
  for(let n of paths)assert(fs.statSync(n).size>10)
  await page.click('#restore');await wait('restored')
  for(let n of paths)assert.equal(fs.readFileSync(n,'utf8'),'original')
  assert.deepEqual(errors,[]);console.log('Browser, reload, builds, install and restore passed')
 }finally{server.kill();if(browser)await browser.close()}
}
test().catch(e=>{console.error(e);process.exitCode=1})







