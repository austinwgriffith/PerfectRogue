let sketch=[],mode='',owner=null,cursor=null
function cancelTool(){mode='';sketch=[];owner=null;cursor=null}
function selectTool(t){
 if(!p)return
 if(mode===t&&t!=='edit'){cancelTool();refresh();return}
 if(spans(room())||room().kind>=8||t==='light'&&room().kind===7)return msg('Select an ordinary room first')
 walk=post=false;cancelTool();mode=t;owner=room();draw()
}

let chosen=null
const snapSize=()=>+$('snap').value>0?+$('snap').value:25
const cmRound=v=>Math.round(v*100)/100
const snapValue=v=>Math.round(v*100/snapSize())*snapSize()/100
function fillShape(s){
 chosen=s
 if(s){
  $('rise').value=(s.cm||0)/100;$('bottom').value=(s.base||0)/100;$('slope').value=s.slope||0
 }
}
function shapeInfo(r){
 const list=r.solids||[],select=$('pick')
 if(!list.includes(chosen))chosen=null
 select.replaceChildren(new Option('Choose a solid ('+list.length+')',-1))
 list.forEach((s,i)=>select.add(new Option('Solid '+(i+1)+' • '+s.points.length+' corners',i)))
 select.value=list.indexOf(chosen)
 for(let id of ['copyShape','rotateShape','removeShape','apply'])$(id).disabled=!chosen
 $('ladder').disabled=!chosen;$('ladder').selectedIndex=(chosen?.ladder??-1)+1
 $('dimensions').textContent=chosen?bounds(chosen.points).map(a=>cmRound(a[1]-a[0])).join(' × ')+' m footprint':''
}
$('ladder').onchange=()=>{if(chosen){record();chosen.ladder=$('ladder').selectedIndex-1;refresh()}}
function bounds(pts){return [0,1].map(j=>{let a=pts.map(p=>p[j]);return [Math.min(...a),Math.max(...a)]})}
function profile(){
 const cm=Math.round(100*Number($('rise').value)),base=Math.round(100*Number($('bottom').value)),slope=+$('slope').value
 if(!Number.isInteger(base)||!Number.isInteger(cm)||base<0||base>=(cm||height(room())*100)||cm>=height(room())*100)throw Error('Choose a base below the top and a top below the ceiling, or 0 for full height')
 return {base,cm,slope}
}
function validPoints(pts){
 if(pts.some(([x,z])=>x<0||z<0||x>room().w||z>room().d))throw Error('Keep the outline inside '+room().name)
 triangulate(pts.map(p=>p.map(v=>Math.round(v*100))))
}
function enterEdit(){cancelTool();walk=post=false;owner=room();mode='edit';refresh()}
function saveShape(s,add=false){
 validPoints(s.points)
 record()
 if(add)(room().solids??=[]).push(s)
 else Object.assign(chosen,s)
 fillShape(add?s:chosen);enterEdit()
}
function attempt(fn){try{fn()}catch(e){msg(e.message)}}
$('geometry').onclick=()=>{selectTool('edit');$('geoTitle').scrollIntoView?.()}
$('pick').onchange=()=>{fillShape(room().solids?.[+$('pick').value]);enterEdit()}
for(const id of ['solid','box','oval','lamp','editShape'])$(id).onclick=()=>selectTool(({lamp:'light',editShape:'edit'})[id]||id)
$('cancel').onclick=()=>{cancelTool();refresh()}
$('finish').onclick=()=>attempt(()=>{
 if(!['solid','box','oval'].includes(mode)||owner!==room())return
 if(mode!=='solid'&&sketch.length!==2)throw Error('Click two opposite corners')
 let pts=sketch
 if(mode!=='solid'){
  const [[x,u],[z,v]]=bounds(pts)
  if(x===u||z===v)throw Error('Choose two different corners')
  pts=mode==='box'?[[x,z],[u,z],[u,v],[x,v]]:Array.from({length:16},(_,j)=>{
   const a=j*Math.PI/8
   return [cmRound((x+u+(u-x)*Math.cos(a))/2),cmRound((z+v+(v-z)*Math.sin(a))/2)]
  })
 }
 saveShape({...profile(),points:pts},true)
})
$('apply').onclick=()=>attempt(()=>{if(chosen)saveShape({...chosen,...profile()})})
$('removeShape').onclick=()=>{if(chosen){record();room().solids.splice(room().solids.indexOf(chosen),1);chosen=null;enterEdit()}}
$('copyShape').onclick=()=>attempt(()=>{
 if(!chosen)return
 const b=bounds(chosen.points),step=snapSize()/100
 for(const [dx,dz] of [[b[0][1]-b[0][0]+step,0],[0,b[1][1]-b[1][0]+step],[step,step],[-step,-step],[step,0],[0,step],[-step,0],[0,-step]]){
  const points=chosen.points.map(([x,z])=>[cmRound(x+dx),cmRound(z+dz)])
  if(points.every(([x,z])=>x>=0&&z>=0&&x<=room().w&&z<=room().d))return saveShape({...chosen,points},true)
 }
 throw Error('No space to offset this copy')
})
$('rotateShape').onclick=()=>attempt(()=>{
 if(!chosen)return
 let [[x,u],[z,v]]=bounds(chosen.points)
 const a=Math.min(x,room().w-(v-z)),b=Math.min(z,room().d-(u-x))
 saveShape({...chosen,ladder:chosen.ladder>=0?[2,3,1,0][chosen.ladder]:-1,slope:[0,3,4,2,1][chosen.slope||0],points:chosen.points.map(([i,j])=>[cmRound(a+v-j),cmRound(b+i-x)])})
})
function geometryHelp(){
 if(!walk||!cam.fly)painting=false
 $('brush3').classList.toggle('on',painting)
 for(let [id,t] of [['box','box'],['oval','oval'],['editShape','edit'],['geometry','edit']])$(id).classList.toggle('on',mode===t)
 $('fly').classList.toggle('on',!!(walk&&cam.fly))
 if(walk&&cam.fly)$('help').textContent='Fly / WASD • Q down • E up • Right-drag look • Drag height • Click to edit • Esc plan'
 $('engine-walk').textContent=walk&&!cam.fly?'Engine Walk here':'Engine Walk'
 if(painting)$('help').textContent='Click to paint • Shift-click to sample • Right-drag to look'
 if(['solid','oval','box','edit'].includes(mode))$('help').textContent=snapSize()+' cm snap / '+(mode==='edit'?'Drag a solid or corner • Shift-click to insert or remove a corner':mode==='solid'?sketch.length+' corners • Click first to close':sketch.length?'Click opposite corner':'Click first corner')
}
$('snap').onchange=()=>draw()
function startShape(e,u,v){
 const r=room(),pts=chosen?.points||[]
 const corner=pts.findIndex(([x,z])=>Math.hypot(u-x,v-z)*scale<=8)
 if(e.shiftKey&&chosen){
  const points=structuredClone(pts)
  if(corner>=0)points.splice(corner,1)
  else{
   let best=Infinity,edge
   pts.forEach(([x,z],i)=>{
    const [a,b]=pts[(i+1)%pts.length],dx=a-x,dz=b-z
    const t=clamp(((u-x)*dx+(v-z)*dz)/(dx*dx+dz*dz),0,1)
    const d=Math.hypot(x+t*dx-u,z+t*dz-v)
    if(d<best){best=d;edge=i}
   })
   if(best*scale>18)return msg('Click near an edge, slightly off its line')
   points.splice(edge+1,0,[snapValue(u),snapValue(v)])
  }
  return attempt(()=>saveShape({...chosen,points}))
 }
 if(corner<0){
  const hit=g.shapes.findLast(s=>s.i===sel&&inside(s,r.x+u,r.z+v))
  fillShape(hit?r.solids[hit.index]:null);refresh()
 }
 if(!chosen)return
 canvas.setPointerCapture(e.pointerId)
 drag={shape:chosen,pts:chosen.points,corner,u,v}
}
function moveShape(e){
 const [x,z]=point(e),{shape,pts,corner,u,v}=drag
 if(shape!==chosen||mode!=='edit')return
 const dx=snapValue(x-room().x-u),dz=snapValue(z-room().z-v)
 if(!drag.changed&&!dx&&!dz)return
 const points=pts.map(([a,b],i)=>corner<0||i===corner?[cmRound(a+dx),cmRound(b+dz)]:[a,b])
 attempt(()=>{
  validPoints(points)
  if(!drag.changed){record();drag.changed=true}
  shape.points=points;refresh()
 })
}
function toolClick(e){
 const r=room(),[x,z]=point(e)
 if(mode==='edit')return startShape(e,x-r.x,z-r.z)
 if(x<r.x||z<r.z||x>r.x+r.w||z>r.z+r.d)return msg('Draw inside '+r.name)
 const u=snapValue(x-r.x),v=snapValue(z-r.z)
 if(mode==='box'||mode==='oval'){
  if(sketch.length===2)sketch.pop()
  sketch.push([u,v]);if(sketch.length===2)$('finish').click();else draw()
 }else if(mode==='solid'){
  if(sketch.length>=3&&sketch[0][0]===u&&sketch[0][1]===v)return $('finish').click()
  sketch.push([u,v]);draw()
 }else{
  let a=clamp(u,.5,r.w-.5),b=clamp(v,.5,r.d-.5)
  let index=(r.lights||[]).findIndex(([s,t])=>Math.hypot(a-s,b-t)<.45)
  if(index<0&&r.lights?.length>=12)return msg('12 fixtures per room')
  record()
  if(index<0)(r.lights??=[]).push([a,b,...lightProfile()]);else r.lights.splice(index,1)
  refresh()
 }
}
function trackOutline(e){
 if(!['solid','box','oval'].includes(mode))return
 const [x,z]=point(e),r=room()
 cursor=[r.x+snapValue(clamp(x-r.x,0,r.w)),r.z+snapValue(clamp(z-r.z,0,r.d))]
 draw()
}
function planDetails(){
 const r=room()
 function polygon(points,closed){
  c.beginPath();for(let [x,z] of points)c.lineTo(x,z)
  if(closed){c.closePath();c.fillStyle='#b07c52';c.fill()}
  c.strokeStyle='#ffce89';c.lineWidth=2/scale;c.stroke()
 }
 for(let s of g.shapes)if(onFloor(p.rooms[s.i],floor))polygon(s.points,true)
 for(let a of p.rooms)if(onFloor(a,floor))for(let [x,z,color] of a.lights||[]){
  c.beginPath();c.arc(a.x+x,a.z+z,5/scale,0,Math.PI*2);c.fillStyle=color||a.tint||'#fff';c.fill()
 }
 if(chosen&&mode==='edit'){
  const pts=chosen.points.map(([x,z])=>[x+r.x,z+r.z])
  polygon(pts,true);c.strokeStyle='#80ffe5';c.stroke()
  for(const [x,z] of pts){c.fillStyle='#80ffe5';c.fillRect(x-4/scale,z-4/scale,8/scale,8/scale)}
 }
 if(cursor&&['solid','box','oval'].includes(mode)){
  const [x,z]=cursor
  c.strokeStyle='#8dffe0';c.lineWidth=1.5/scale
  c.beginPath();c.arc(x,z,4/scale,0,2*Math.PI);c.stroke()
  let text='X '+cmRound(x-r.x)+' • Z '+cmRound(z-r.z)
  if(sketch.length){
   let [a,b]=sketch.at(-1);a+=r.x;b+=r.z
   c.beginPath()
   if(mode==='box')c.rect(a,b,x-a,z-b)
   if(mode==='oval')c.ellipse((x+a)/2,(z+b)/2,Math.abs(x-a)/2,Math.abs(z-b)/2,0,0,2*Math.PI)
   if(mode==='solid'){c.moveTo(a,b);c.lineTo(x,z)}
   c.stroke()
   text=mode==='solid'?cmRound(Math.hypot(x-a,z-b))+' m':cmRound(Math.abs(x-a))+' × '+cmRound(Math.abs(z-b))+' m'
  }
  c.font='bold '+13/scale+'px Consolas';c.fillStyle='#bdfff1';c.fillText(text,x,z-12/scale)
 }
 if(sketch.length){
  const pts=sketch.map(([x,z])=>[r.x+x,r.z+z]);polygon(pts,false)
  for(let [x,z] of pts){c.fillStyle='#ffcb77';c.fillRect(x-3/scale,z-3/scale,6/scale,6/scale)}
 }
}
function inspector(r){
 shapeInfo(r)
 const fields=$('lighting');fields.replaceChildren()
 for(let [key,title,def,min,max] of [['power','Intensity %',100,10,200],['ambient','Ambient %',-1,-1,100],['reach','Radius (cm)',0,0,1500],['tint','Tint','#ffffff']]){
  const label=document.createElement('label'),el=document.createElement('input')
  label.textContent=title;el.type=key==='tint'?'color':'number'
  if(key!=='tint'){el.min=min;el.max=max}
  el.value=r[key]??def
  el.onchange=()=>{record();r[key]=key==='tint'?el.value:clamp(Math.round(+el.value),min,max);refresh()}
  label.append(el);fields.append(label)
 }
 for(let [j,title] of ['Floor','Walls','Ceiling'].entries()){
  let el=document.createElement('select'),label=document.createElement('label')
  label.textContent=title;el.add(new Option('Inherit',-1))
  for(let k=0;k<variantCount(p.style);k++)el.add(new Option('Variant '+k,k))
  el.value=r.surfaces?.[j]??-1
  el.onchange=()=>{record();(r.surfaces??=[-1,-1,-1])[j]=+el.value;refresh()}
  label.append(el);fields.append(label)
 }
}
$('resetLight').onclick=()=>{record();for(let k of ['power','ambient','reach','tint','lights','surfaces'])delete room()[k];refresh()}

$('workshop').onclick=()=>{
 if(!p||busy)return
 record();cancelTool();post=false;p=workshop(true);sel=floor=0;refresh();fit()
}

function fieldInt(id,min,max){return clamp(Math.round(+$(id).value),min,max)}
function lightProfile(){return [$('bulb').value,fieldInt('watts',0,200),fieldInt('rangeLight',0,1500)]}
$('relight').onclick=()=>{
 if(!room().lights?.length)return msg('Place fixtures first')
 record();room().lights=room().lights.map(([x,z])=>[x,z,...lightProfile()]);refresh()
}
let palette=[],atlas=null,brush=0,painting=false
function selectBrush(id){
 brush=id
 $('brushName').textContent=id?palette[id-1]?.name||'Loading':'Select a finish'
 for(const btn of $('swatches').children)btn.classList.toggle('on',btn.value===String(id))
}
function finishFace(i,face,solid,sample=false,clear=false){
 const obj=solid==null?p.rooms[i]:p.rooms[i].solids[solid]
 if(!obj||face==null)return msg('Select a paintable face first')
 if(sample){
  const paint=obj.paint?.[face]
  if(!paint)return msg('This surface uses the room theme')
  selectBrush(paint.id);$('repeatTex').value=paint.scale;$('angleTex').selectedIndex=paint.turn;$('uTex').value=paint.u;$('vTex').value=paint.v
  return msg('Sampled '+$('brushName').textContent)
 }
 if(!clear&&!brush)return msg('Choose a material first')
 record()
 ;(obj.paint??=[])[face]=clear?null:{id:brush,scale:fieldInt('repeatTex',25,400),turn:$('angleTex').selectedIndex,u:fieldInt('uTex',-999,999),v:fieldInt('vTex',-999,999)}
 if(walk&&cam.fly){
  g=layout(p);mesh();draw();$('state').textContent='Unsaved edits';msg(g.errors[0]||'Painted '+p.rooms[i].name)
 }else refresh()
}
for(const id of ['paint','unpaint'])$(id).onclick=()=>{
 const face=$('face').selectedIndex
 if(face>=6&&!chosen)return msg('Select a solid first')
 finishFace(sel,face>=6?face-6:face,face>=6?room().solids.indexOf(chosen):null,false,id==='unpaint')
}
$('brush3').onclick=()=>{
 if(!walk||!cam.fly){$('fly').click();painting=false}
 painting=!!(walk&&cam.fly&&!painting)
 draw()
}

$('overlay').onchange=()=>{walk=false;draw()}
function drawInspection(){
 const layer=$('overlay').selectedIndex
 for(const a of grouped)if(onFloor(a,floor)){c.strokeStyle='#f6c883';c.lineWidth=5/scale;c.strokeRect(a.x,a.z,a.w,a.d)}
 function line(x,z,u,v,color,w=2){c.beginPath();c.moveTo(x,z);c.lineTo(u,v);c.strokeStyle=color;c.lineWidth=w/scale;c.stroke()}
 function dot(x,z,text,color){
  c.fillStyle=color;c.beginPath();c.arc(x,z,5/scale,0,Math.PI*2);c.fill()
  if(text){c.font=12/scale+'px Consolas';c.fillText(text,x,z-8/scale)}
 }
 for(const [along,side,l,t,i] of g.ladders)if(onFloor(p.rooms[i],floor))dot(along?l:t+.5,along?t+.5:l,'L','#fff')
 if(layer===1)for(const d of g.doors)if(d.f===floor){
  const a=p.rooms[d.i],b=p.rooms[d.j],m=(d.l+d.r)/2,x=d.vertical?d.line:m,z=d.vertical?m:d.line
  for(const r of [a,b])line(x,z,r.x+r.w/2,r.z+r.d/2,d.pane?'#72baff':'#82f6ab')
  dot(x,z,d.locked?'Locked':d.pane?'Glass':d.lift?'Lift':'','#ffca70')
 }
 if(layer===2){
  for(const [a,b,u,v,h,i,f] of g.walls)if(f===floor)line(a,b,u,v,'#ff7b75',5)
  for(const o of g.objects)if(o.id>=-1&&onFloor(p.rooms[o.i],floor)){c.strokeStyle='#ff6868';c.lineWidth=2/scale;c.strokeRect(o.x-o.hx,o.z-o.hz,2*o.hx,2*o.hz)}
 }
 if(layer===3){
  for(const [i,x,y,z] of g.routes)if(onFloor(p.rooms[i],floor))dot(x/100+56,z/100+56,scale>30?y+' cm':'','#84ffb8')
  for(const d of g.doors)if(!d.pane&&d.f===floor)dot(d.vertical?d.line:(d.l+d.r)/2,d.vertical?(d.l+d.r)/2:d.line,'','#8dc5ff')
 }
 if(layer===4)for(const [i,r] of p.rooms.entries())if(onFloor(r,floor)){
  const cost=g.shapes.filter(s=>s.i===i).reduce((n,s)=>n+s.points.length*4,0)+g.objects.filter(o=>o.i===i).length*16+g.doors.filter(d=>d.i===i||d.j===i).length*6
  c.fillStyle='hsla('+Math.max(0,120-cost/2)+',85%,50%,.4)';c.fillRect(r.x,r.z,r.w,r.d)
  dot(r.x+r.w/2,r.z+r.d/2,'Weight '+cost,'white')
 }
}
function copyRooms(){return structuredClone(grouped.size?p.rooms.filter(a=>grouped.has(a)):[room()])}
$('copyRooms').onclick=()=>{clipboardRooms=copyRooms();msg(clipboardRooms.length+' rooms copied')}
function insertRooms(list){
 if(!list?.length||list.length+p.rooms.length>48)return msg('Copy a group first. Limit 48 rooms.')
 const rooms=structuredClone(list),a=room(),x=Math.min(...rooms.map(r=>r.x)),z=Math.min(...rooms.map(r=>r.z))
 const w=Math.max(...rooms.map(r=>r.x+r.w))-x,d=Math.max(...rooms.map(r=>r.z+r.d))-z
 const spots=[[a.x+a.w,a.z],[a.x-w,a.z],[a.x,a.z+a.d],[a.x,a.z-d]]
 const dest=spots.find(([u,v])=>u>=1&&v>=1&&u+w<=111&&v+d<=111&&rooms.every(r=>p.rooms.every(b=>r.x+u-x>=b.x+b.w||r.x+r.w+u-x<=b.x||r.z+v-z>=b.z+b.d||r.z+r.d+v-z<=b.z||![0,1,2].some(f=>onFloor(r,f)&&onFloor(b,f)))))
 if(!dest)return msg('No space beside the selected room')
 const names=new Set(p.rooms.map(r=>r.name)),keys=new Map()
 for(const r of rooms){
  let n=2,label=r.name
  while(names.has(label))label=r.name+' '+n++
  names.add(label);keys.set(r.uid||r.name,label);r.name=label;delete r.uid
  r.x+=dest[0]-x;r.z+=dest[1]-z
 }
 for(const r of rooms){
  const edges={}
  for(const [key,val] of Object.entries(r.edges||{})){
   const [l,b,f]=key.split('/')
   if(keys.has(l)&&keys.has(b))edges[[keys.get(l),keys.get(b),f].join('/')]=val
  }
  r.edges=edges
 }
 layout({...p,rooms:p.rooms.concat(rooms)})
 record();sel=p.rooms.length;p.rooms.push(...rooms);grouped=new Set(rooms);refresh();fit()
}
$('pasteRooms').onclick=()=>attempt(()=>insertRooms(clipboardRooms))
