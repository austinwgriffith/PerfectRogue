;(()=>{
 const dialog=$('native'),status=t=>$('nativeStatus').textContent=t
 const menu=(id,values)=>$(id).replaceChildren(...values.map(([v,t])=>new Option(t,v)))
 let source,data,list=[],pending={},edits={},history=[],redo=[],working=false,targets=[]
 const selected=()=>data.rows[+$('nativeRow').value]
 const value=r=>({...r.v,...edits[r.id]})
 const padOf=r=>data.pads[value(r).Pad]
 const coords=r=>{
  const v=value(r)
  if(v.Pad!=null)return padOf(r)?coords(padOf(r)):[]
  const a=[]
  for(let k=1;v['X'+k]!=null;k++)a.push([v['X'+k],v['Y'+k],v['Z'+k]])
  return a
 }
 async function request(route,body,zip){
  const res=await fetch(route,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)})
  if(!res.ok)throw Error(await res.text())
  if(!zip)return res.text()
  const a=document.createElement('a')
  a.href=URL.createObjectURL(await res.blob());a.download=zip+'.zip';a.click()
  setTimeout(()=>URL.revokeObjectURL(a.href),5000)
  return 'Exported '+zip+'.zip'
 }
 async function run(fn){
  if(working)return
  working=true;status('Reading map…')
  try{await fn()}catch(e){status(e.message)}finally{working=false}
 }
 $('importTiles').onclick=async()=>{
  keys={};dialog.showModal()
  try{const ids=await (await fetch('native-list')).json();menu('installed',ids.map(id=>[id,id]));$('nativeLoad').disabled=!ids.length}catch{status('No installed map list. Choose local files.')}
 }
 dialog.onkeydown=e=>e.stopPropagation()
 $('nativeClose').onclick=()=>dialog.close()
 $('bundle').onclick=()=>run(async()=>status(await request('export',{base,project:p},'studio69')))
 function load(src){
  return run(async()=>{
   if(Object.keys(edits).length&&!confirm('Replace native edits? Export first to keep them.'))return summary()
   const next=JSON.parse(await request('native-open',src))
   source=src;data=next;edits={};history=[];redo=[]
   data.pads=data.rows.filter(r=>r.type==='Pad')
   $('nativeProject').hidden=!data.project
   $('nativeWorkspace').hidden=false
   menu('nativeRoom',[[0,'All rooms'],...Array.from({length:data.n},(_,i)=>[i+1,'Room '+(i+1)])])
   $('nativeType').value='Collision';filter(true)
   if(data.project)status(data.id+' includes editable Studio source. Open Studio source for normal room and object tools.')
  })
 }
 $('nativeLoad').onclick=()=>load({id:$('installed').value})
 $('nativeFiles').onclick=()=>$('nativeInput').click()
 $('nativeClear').onclick=()=>{pending={};status('File selection cleared')}
 $('nativeInput').onchange=async e=>{
  try{
   for(const f of e.target.files){
    if(f.size>16000000)throw Error('Map file too large')
    const bytes=new Uint8Array(await f.arrayBuffer())
    let str=''
    for(let i=0;i<bytes.length;i+=8192)str+=String.fromCharCode(...bytes.subarray(i,i+8192))
    if(/\.zip$/i.test(f.name)){pending={};return load({archive:btoa(str)})}
    if(/^(bg_[\w-]+(\.seg|_tilesZ|_padsZ)|Ump_setup[\w-]+Z|[\w-]+\.(json|txt|cfg|events|sky))$/.test(f.name))pending[f.name]=btoa(str)
   }
   const files=Object.keys(pending)
   status('Selected '+files.join(', ')+' — add remaining files')
   if(files.filter(k=>/(_tilesZ|_padsZ|\.seg|^Ump_setup[\w-]+Z)$/.test(k)).length>=4){
    const src={uploads:pending};pending={};await load(src)
   }
  }catch(err){status(err.message)}finally{e.target.value=''}
 }
 $('nativePlan').onclick=()=>run(async()=>{
  const next=parse(await request('native-plan',{...source,version:data.version,edits}))
  if(!confirm('Create an editable room plan? Materials, custom meshes, scripts and unsupported objects may change. Your original native workspace stays available.'))return summary()
  record();p=next;sel=floor=0;refresh();fit();dialog.close()
  msg(g.errors[0]||'Converted to rooms. Review geometry, materials, props and routes before publishing.')
 })
 $('nativeProject').onclick=()=>{
  try{
   if(Object.keys(edits).length&&!confirm('Open the original source without native record edits?'))return
   const next=parse(JSON.stringify(data.project))
   record();p=next;sel=floor=0;refresh();fit();dialog.close()
  }catch(e){status(e.message)}
 }
 for(const [id,route] of [['nativeExport','native-export'],['nativeWalk','native-walk'],['nativePlay','native-play']]){
  $(id).onclick=()=>run(async()=>status(await request(route,{...source,version:data.version,edits},id==='nativeExport'?data.id:null)))
 }
 function summary(){
  status(data.id+'  /  '+data.n+' rooms  /  '+data.rows.length+' records  /  '+Object.keys(edits).length+' modified'+(data.project&&Object.keys(edits).length?' / Native edits export without the original editable source.':''))
  $('nativeUndo').disabled=!history.length;$('nativeRedo').disabled=!redo.length
 }
 function filter(types){
  const room=+$('nativeRoom').value,rows=data.rows.filter(r=>!room||r.room===room)
  if(types){
   const old=$('nativeType').value,keys=[...new Set(rows.map(r=>r.type))]
   menu('nativeType',keys.map(k=>[k,k]))
   $('nativeType').value=keys.includes(old)?old:'Collision'
   if(!$('nativeType').value)$('nativeType').selectedIndex=0
  }
  list=rows.filter(r=>r.type===$('nativeType').value)
  menu('nativeRow',list.map(r=>[r.id,'Room '+r.room+' / '+r.type+' '+(r.index??r.id)+(r.v.Model!=null?' / model '+r.v.Model:'')]))
  inspect()
 }
 function select(i){$('nativeRow').selectedIndex=(i+list.length)%list.length;inspect()}
 $('nativeRoom').onchange=()=>filter(true)
 $('nativeType').onchange=()=>filter(false)
 $('nativeRow').onchange=inspect
 $('nativeNext').onclick=()=>select($('nativeRow').selectedIndex+1)
 $('nativePrev').onclick=()=>select($('nativeRow').selectedIndex-1)
 function commit(changes){
  if(!changes.length)return
  history.push(changes.map(([r,k,v])=>[r,k,value(r)[k],v]))
  if(history.length>80)history.shift()
  redo=[];apply(history.at(-1),3)
 }
 function apply(changes,col){
  for(const a of changes){
   const [r,k]=a,v=a[col],o=edits[r.id]??={}
   if(v===r.v[k])delete o[k];else o[k]=v
   if(!Object.keys(o).length)delete edits[r.id]
  }
  inspect()
 }
 $('nativeUndo').onclick=()=>{if(history.length){redo.push(history.pop());apply(redo.at(-1),2)}}
 $('nativeRedo').onclick=()=>{if(redo.length){history.push(redo.pop());apply(history.at(-1),3)}}
 $('applyPlane').onclick=()=>{
  const y=+$('planeY').value,dy=+$('planeMove').value,changes=[]
  if(!Number.isInteger(y)||!Number.isInteger(dy)||!dy)return status('Enter whole centimetres')
  for(const r of data.rows){
   const v=value(r)
   for(const k in v)if((/^Y\d+$/.test(k)&&r.type!=='Room'||r.type==='Room'&&/^(Min|Max) Y$/.test(k))&&(v[k]===y||r.type==='Pad'&&v[k]===y+1))changes.push([r,k,v[k]+dy])
  }
  if(!changes.length)return status('No points on this plane')
  commit(changes);$('planeY').value=y+dy
 }
 const spatial=new Set(['Vertex','Collision','Portal','Light'])
 function movePoint(r,k,v){
  const key=k[0],j=k.slice(1)
  if(!$('weld').checked||!spatial.has(r.type)||!/^[XYZ][0-9]+$/.test(k))return [[r,k,v]]
  const old=value(r),changes=[]
  for(const q of data.rows)if(spatial.has(q.type)){
   const current=value(q)
   for(let t=1;current['X'+t]!=null;t++)if('XYZ'.split('').every(a=>current[a+t]===old[a+j]))changes.push([q,key+t,v])
  }
  return changes
 }
 function inspect(){
  const r=selected(),box=$('nativeFields');box.replaceChildren()
  if(!r)return
  for(const [key,val] of Object.entries(value(r))){
   const label=document.createElement('label'),input=document.createElement('input')
   label.textContent=key;input.type='number';input.step='any';input.value=val
   input.onchange=()=>{if(input.value&&Number.isFinite(+input.value))commit(movePoint(r,key,+input.value))}
   label.append(input);box.append(label)
  }
  $('nativeInfo').textContent=r.v.Pad!=null?'Edit the referenced pad to move this object. Setup words are unsigned 32-bit values.':r.type==='Vertex'?'Mesh positions are in world coordinates. Use linked points to keep matching collision vertices aligned.':''
  summary();drawNative()
 }
 function drawNative(){
  const el=$('nativeMap'),ctx=el.getContext('2d'),room=+$('nativeRoom').value,mode=$('projection').selectedIndex
  ctx.clearRect(0,0,el.width,el.height)
  const project=([x,y,z])=>[[x,z],[x,-y],[z,-y],[(x-z)*.86,(x+z)*.5-y]][mode]
  const visible=data.rows.filter(r=>(!room||r.room===room)&&['Collision','Portal','Pad'].includes(r.type))
  const lines=visible.map(r=>[r,coords(r).map(project)])
  let x=Infinity,y=Infinity,u=-Infinity,v=-Infinity
  for(const [,pts] of lines)for(const [a,b] of pts){x=Math.min(x,a);u=Math.max(u,a);y=Math.min(y,b);v=Math.max(v,b)}
  if(!isFinite(x))return
  const scale=Math.min(940/(u-x||1),505/(v-y||1))
  const screen=([a,b])=>[500+(a-(x+u)/2)*scale,282+(b-(y+v)/2)*scale]
  function stroke(points,color,size){
   if(!points.length)return
   ctx.strokeStyle=ctx.fillStyle=color;ctx.lineWidth=size;ctx.beginPath()
   for(const pt of points){const [a,b]=screen(pt);ctx.lineTo(a,b);if(points.length===1||size>2)ctx.fillRect(a-size,b-size,2*size,2*size)}
   ctx.closePath();ctx.stroke()
  }
  for(const [r,pts] of lines)stroke(pts,{Collision:'#64d5c35e',Portal:'#ffca70',Pad:'#77a9ff'}[r.type],r.type==='Collision'?1:2)
  targets=[]
  list.forEach((r,i)=>{
   const pts=coords(r).map(project)
   if(r.type==='Vertex')stroke(pts,'#c6d7f5',1)
   pts.forEach((pt,j)=>targets.push([...screen(pt),i,j+1,scale]))
  })
  stroke(coords(selected()).map(project),'#ff7979',4)
 }
 $('projection').onchange=drawNative
 let dragPoint
 const map=$('nativeMap')
 const mouse=e=>[e.offsetX*map.width/map.clientWidth,e.offsetY*map.height/map.clientHeight]
 map.onpointerdown=e=>{
  const [x,y]=mouse(e)
  let best=Infinity,target
  for(const t of targets){const d=Math.hypot(x-t[0],y-t[1]);if(d<best){best=d;target=t}}
  if(!target)return
  const [,,i,j,scale]=target
  select(i)
  const r=selected(),mode=$('projection').selectedIndex
  if(best>18||mode===3||!spatial.has(r.type)&&r.type!=='Pad')return
  map.setPointerCapture(e.pointerId)
  dragPoint={x,y,r,j,scale,mode}
 }
 map.onpointercancel=()=>{dragPoint=null}
 map.onpointerup=e=>{
  if(!dragPoint)return
  const {x,y,r,j,scale,mode}=dragPoint;dragPoint=null
  const [a,b]=mouse(e)
  if(Math.hypot(x-a,y-b)<3)return
  const u=(mode===2?'Z':'X')+j,v=(mode===0?'Z':'Y')+j
  commit([...movePoint(r,u,value(r)[u]+Math.round((a-x)/scale)),...movePoint(r,v,value(r)[v]+Math.round((b-y)*(mode?-1:1)/scale))])
 }
})()
