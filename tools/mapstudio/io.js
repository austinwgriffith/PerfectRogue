function parse(data){
 let project=JSON.parse(data)
 layout(project)
 if(!project.rooms.length)throw Error('At least one room required')
 return project
}
async function sync(){
 if(busy||drag)return
 try{
  let data=await (await fetch('draft.json')).text()
  if(busy||drag||data===base)return
  if(p&&dirty())return $('state').textContent='Disk changed • download before reload'
  let next=parse(data)
  base=data;p=next;past=[];future=[];sel=Math.min(sel,p.rooms.length-1);refresh();fit()
 }catch(e){msg('Cannot read draft • '+e.message)}
}
async function action(type){
 if(!p||busy)return
 if(['install','request'].includes(type)&&dirty())return msg('Save draft before continuing')
 if(type==='request'&&!$('note').value.trim())return msg('Describe your change first')
 if(['install','restore'].includes(type)&&!confirm('Game closed? Replace Grid 5 with '+(type==='install'?'this draft':'the original backup')+'?'))return
 const engine=type==='engine-walk'||type==='engine-play'
 if(engine){
  msg('Building current map and starting '+$(type).textContent+'...')
  $('engine-walk').disabled=$('engine-play').disabled=true
 }
 busy=true
 try{
  let res=await fetch(type,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({base,project:p,corpseLimit:Number($('corpseLimit').value),restart:$('restart').checked,camera:walk&&!cam.fly&&type==='engine-walk'?cam:null,note:{room:room().name,index:sel,text:$('note').value}})})
  let text=await res.text()
  if(!res.ok)throw Error(text)
  if(type==='save'){base=text;refresh();msg('Saved draft.json')}
  else msg(text)
 }catch(e){msg(e.message)}finally{busy=false;if(engine)$('engine-walk').disabled=$('engine-play').disabled=false}
}
for(let id of ['save','request','build','install','restore','engine-walk','engine-play'])$(id).onclick=()=>action(id)
$('download').onclick=()=>{
 const a=document.createElement('a')
 a.href=URL.createObjectURL(new Blob([JSON.stringify(p,null,2)],{type:'application/json'}))
 a.download='map.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000)
}
$('open').onclick=()=>$('file').click()
$('file').onchange=async e=>{
 try{let next=parse(await e.target.files[0].text());record();p=next;sel=0;refresh();fit()}catch(err){msg(err.message)}
 e.target.value=''
}
onbeforeunload=e=>{if(p&&dirty()){e.preventDefault();e.returnValue=true}}
const viewport=canvas.parentElement
new ResizeObserver(()=>{
 canvas.width=viewport.clientWidth;canvas.height=viewport.clientHeight
 if(p){if(walk)draw();else fit()}
}).observe(viewport)
sync();setInterval(sync,1500)

let titles=[]
async function catalogRefresh(slot){
 try{
  const res=await fetch('catalog')
  titles=await res.json()
  const history=await (await fetch('archives')).json()
  $('archives').replaceChildren(...history.map(a=>new Option(a.title+' • '+new Date(a.time).toLocaleString(),a.id)))
  $('recover').disabled=!history.length
  $('slot').replaceChildren(...titles.map((v,i)=>new Option((i+1)+'  /  '+(v||'Available'),i+1)))
  $('slot').value=slot||(titles.indexOf('')+1||1)
 }catch(e){msg(e.message)}
}
catalogRefresh()
$('reopen').onclick=()=>openPublished('map-'+$('slot').value)
$('recover').onclick=()=>openPublished('archive-'+$('archives').value)
async function openPublished(path){
 if(busy||!p)return
 try{
  const res=await fetch(path)
  if(!res.ok)throw Error('Select a published map')
  const next=parse(await res.text())
  record();p=next;sel=floor=0;$('title').value=next.name;refresh();fit()
 }catch(e){msg(e.message)}
}
for(const route of ['publish','retire'])$(route).onclick=async()=>{
 if(!p||busy)return
 const slot=+$('slot').value,expected=titles[slot-1],title=$('title').value.trim()||p.name
 if(route==='publish'&&!title)return msg('Enter a map name')
 if(route==='retire'&&!expected)return msg('Select a published map')
 if(expected&&!confirm('Archive '+expected+(route==='publish'?' and replace it with '+title:'')+'?'))return
 busy=true
 try{
  const res=await fetch(route,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({slot,title,expected,base,project:{...p,name:title}})})
  msg(await res.text());await catalogRefresh(slot)
 }catch(e){msg(e.message)}finally{busy=false}
}

async function loadPalette(){
 palette=await (await fetch('palette')).json()
 atlas=document.createElement('canvas');atlas.width=atlas.height=1024
 const ctx=atlas.getContext('2d')
 for(const [i,p] of palette.entries()){
  const tile=document.createElement('canvas'),btn=document.createElement('button')
  tile.width=tile.height=64
  const c=tile.getContext('2d'),img=c.createImageData(64,64),bytes=atob(p.data)
  for(let k=0;k<4096;k++){
   const ix=bytes.charCodeAt(k>>1)>>(k%2?0:4)&15
   img.data.set([...p.colors[ix],255],4*k)
  }
  c.putImageData(img,0,0);ctx.drawImage(tile,i%16*64,Math.floor(i/16)*64)
  btn.title=p.name+' • '+p.desc;btn.value=i+1;btn.onclick=()=>selectBrush(i+1)
  btn.append(tile);$('swatches').append(btn)
 }
 $('searchTex').oninput=()=>{for(const b of $('swatches').children)b.hidden=!b.title.toLowerCase().includes($('searchTex').value.toLowerCase())}
 if(program){uploadAtlas();if(walk)draw()}
}
loadPalette().catch(e=>msg('Material palette unavailable • '+e.message))

const prefabs=new Map(JSON.parse(localStorage.getItem('studio-prefabs')||'[]'))
function listPrefabs(){$('prefabs').replaceChildren(...Array.from(prefabs.keys(),name=>new Option(name,name)))}
listPrefabs()
$('storePrefab').onclick=()=>attempt(()=>{
 const name=$('prefabName').value.trim()
 if(!name)throw Error('Name this prefab first')
 if(prefabs.has(name)&&!confirm('Replace '+name+'?'))return
 prefabs.set(name,copyRooms());localStorage.setItem('studio-prefabs',JSON.stringify([...prefabs]));listPrefabs();$('prefabs').value=name
})
$('loadPrefab').onclick=()=>attempt(()=>insertRooms(prefabs.get($('prefabs').value)))
$('audit').onclick=async()=>{
 if(busy)return
 busy=true
 try{
  const res=await fetch('audit',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({base,project:p})})
  if(!res.ok)throw Error(await res.text())
  const a=await res.json()
  $('results').textContent=[a.planes.length+' rooms',a.missing.length+' missing collision segments',...new Set(a.missing.map(m=>m[0])),a.blocked.length+' possibly blocked openings',...a.blocked].join(' • ')
 }catch(e){$('results').textContent=e.message}finally{busy=false}
}

$('probe').onclick=async()=>{
 if(busy)return
 busy=true;$('shots').replaceChildren();msg('Capturing two engine views per ordinary room…')
 try{
  const res=await fetch('probe',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({base,project:p})})
  if(!res.ok)throw Error(await res.text())
  const {shots,nav}=await res.json()
  for(const shot of shots){
   const link=document.createElement('a'),img=document.createElement('img')
   img.width=125;img.src=link.href=shot.name+'.bmp';link.target='_blank'
   img.title=img.alt=shot.room;img.style.border=shot.warn?'2px solid orange':'2px solid transparent'
   link.append(img);$('shots').append(link)
  }
  msg(shots.length+' views captured. '+shots.filter(s=>s.warn).length+' to inspect.')
  $('results').textContent=nav
 }catch(e){msg(e.message)}finally{busy=false}
}

$('shells').onclick=()=>$('tiles').click()
$('tiles').onchange=async e=>{
 try{
  const file=e.target.files[0]
  if(!file)return
  const data=new Uint8Array(await file.arrayBuffer())
  if(data[0]!==17||data[1]!==115)throw Error('Choose a native bg_*_tilesZ file')
  const input=new Blob([data.subarray(5)]).stream().pipeThrough(new DecompressionStream('deflate-raw'))
  const next=recoverPlan(await new Response(input).arrayBuffer())
  record();p=next;sel=floor=0;refresh();fit();$('native').close()
  msg('Recovered room shells only. Check doors, lifts, stairs and heights before building.')
 }catch(e){$('nativeStatus').textContent=e.message}finally{e.target.value=''}
}
const panels=document.querySelectorAll('aside h3')
panels.forEach((el,i)=>$('jump').add(new Option(el.textContent,i)))
$('jump').onchange=()=>{panels[$('jump').value]?.scrollIntoView();$('jump').value=''}

$('ai').onclick=async()=>{
 if(busy||!p)return
 const text=$('note').value.trim()
 if(!text)return msg('Enter a map change first')
 if(!await (await fetch('ai-enabled')).json())return $('aiStatus').textContent='Set OPENAI_API_KEY before launching to enable independent API edits, or use Prepare request with this chat.'
 if(!confirm('Send the current map JSON and request to OpenAI? This uses your API billing. No game assets or other files are sent.'))return
 const before=JSON.stringify(p)
 busy=true;$('aiStatus').textContent='Validating a proposed map…'
 try{
  const response=await fetch('propose',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({base,project:p,note:{index:sel,room:room().name,text}})})
  if(!response.ok)throw Error(await response.text())
  const next=parse(await response.text())
  if(before!==JSON.stringify(p))throw Error('Map changed while waiting. Current edits preserved.')
  record();p=next;sel=Math.min(sel,p.rooms.length-1);refresh();fit()
  $('aiStatus').textContent='Preview only. Undo to discard or Save draft to accept.'
 }catch(e){$('aiStatus').textContent=e.message}finally{busy=false}
}
