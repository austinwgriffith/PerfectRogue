const $=id=>document.getElementById(id), canvas=$('view'),c=canvas.getContext('2d')
let grouped=new Set(),clipboardRooms=[]
let floor=0,p,base,sel=0,g,scale=16,ox,oy,drag,walk=false,post=false,cam,keys={},past=[],future=[],busy=false
const room=()=>p.rooms[sel], msg=s=>$('msg').textContent=s
const dirty=()=>JSON.stringify(p)!==JSON.stringify(JSON.parse(base))
const clamp=(x,a,b)=>Math.max(a,Math.min(x,b))
const colors=['#72e1cb','#f6bb7c','#98bdff','#dca0ff','#e7ba76','#89bfff','#f8b5ab','#a2b8a4']
function snapshot(){return structuredClone({p,sel})}
function record(){past.push(snapshot());if(past.length>100)past.shift();future=[]}
function historyMove(a,b){
 if(!a.length)return
 b.push(snapshot());({p,sel}=a.pop());refresh()
}
function refresh(){
 walk=false;g=layout(p)
 for(const a of grouped)if(!p.rooms.includes(a))grouped.delete(a)
 if(!onFloor(room(),floor))floor=room().level||0
 $('spawnRules').selectedIndex=p.authored?1:0
 $('sky').selectedIndex=p.sky||0
 $('style').selectedIndex=p.style
 $('width').value=p.width
 $('rooms').replaceChildren(...p.rooms.map((r,i)=>new Option((i?'':'★ ')+(spans(r)?'['+((r.level||0)+1)+'+'+((r.level||0)+2)+'] ':'['+((r.level||0)+1)+'] ')+r.name,i)))
 $('rooms').selectedIndex=sel
 const f=$('fields');f.replaceChildren()
 let r=room()
 if(owner!==r)cancelTool()
 inspector(r)
 for(const [key,title] of Object.entries({name:'Name',x:'X',z:'Z',w:'Width (m)',d:'Depth (m)'})){
  if((key==='d'&&r.kind===8)||(key==='w'&&r.kind===9)||(key==='h'&&(spans(r)||r.kind>=8)))continue
  let l=document.createElement('label'),el=document.createElement('input')
  l.textContent=title
  if(key==='name')l.className='wide'
  else el.type='number'
  el.value=r[key];el.onchange=()=>{
   record();if(key==='name')r.uid??=r.name
   r[key]=key==='name'?el.value.trim()||'Room':clamp(Math.round(+el.value),['x','z'].includes(key)?1:3,key==='h'?10:110)
   refresh()
  }
  l.append(el);f.append(l)
 }
 function metres(key,title,value){
  const label=document.createElement('label'),el=document.createElement('input')
  label.textContent=title;el.type='number';el.step='0.01';el.value=Math.round(value*100)/100
  el.onchange=()=>{
   if(!el.value||!Number.isFinite(+el.value))return refresh()
   record();r[key]=Math.round(+el.value*100)/100;refresh()
  }
  label.append(el);f.append(label)
 }
 metres('elevation','Floor Y (m)',elevation(r))
 if(spans(r))metres('upper','Upper Y (m)',upper(r))
 if(!(r.kind>=8))metres('clearance',spans(r)?'Above upper (m)':'Clearance (m)',height(r)-(spans(r)?upper(r)-elevation(r):0))
 const align=document.createElement('button')
 align.textContent='Align level to selected Y'
 align.className='wide'
 align.onclick=()=>{
  record()
  const value=landing(r,floor)
  for(const a of p.rooms)if(onFloor(a,floor)){
   if((a.level||0)===floor){if(spans(a))a.upper=upper(a);a.elevation=value}
   else a.upper=value
  }
  refresh()
 }
 f.append(align)
 function choice(parent,title,values,value,change){
  let label=document.createElement('label'),e=document.createElement('select');label.textContent=title
  values.forEach((v,i)=>e.add(new Option(v,i)));e.selectedIndex=value
  e.onchange=()=>{record();change(e.selectedIndex);refresh()}
  label.append(e);parent.append(label)
 }
 choice(f,'Structure',kinds,r.kind||0,k=>{r.kind=k;if(spans(r))r.level=Math.min(1,r.level||0);r.w=Math.max(3,r.w);r.d=Math.max(3,r.d);if(k===5)r.w=r.d=4;if(k===8)r.d=1;if(k===9)r.w=1})
 choice(f,spans(r)?'Connect levels':'Level',spans(r)?['1 to 2','2 to 3']:['Ground','Upper','Third'],r.level||0,v=>r.level=v)
 if(ramp(r))choice(f,'Flight',['Automatic','Smooth ramp','Stairs'],r.flight||0,v=>r.flight=v)
 if(r.kind===5)choice(f,'Board from',['West','East','North','South'],r.side||0,v=>r.side=v)
 choice(f,'Room type',['Office','Hall','Storage','Lab'],r.type||0,v=>r.type=v)
 choice(f,'Material variant',Array.from({length:variantCount(p.style)},(_,i)=>'Variant '+i),r.theme||0,v=>r.theme=v)
 const panel=$('edges');panel.replaceChildren()
 for(let link of g.links.filter(l=>l.f===floor&&(l.i===sel||l.j===sel)&&!l.lift&&!l.pane)){
  let a=p.rooms[link.i],b=p.rooms[link.j]
  const h=document.createElement('h3');h.textContent='To '+(a===r?b:a).name
  const row=document.createElement('section');panel.append(h,row)
  const update=patch=>{a.edges??={};a.edges[link.key]={...a.edges[link.key],...patch}}
  choice(row,'Passage',['Open','Door','Wall'],link.mode,v=>update({mode:v}))
  if(link.mode===1)choice(row,'Lock',['Unlocked','Locked','Switch 1','Switch 2','Switch 3','Switch 4'],link.locked,v=>update({locked:v}))
  choice(row,'Width',['Default',...Array.from({length:Math.min(12,link.len)},(_,i)=>(i+1)+' m')],a.edges?.[link.key]?.width||0,v=>update({width:v}))
  choice(row,'Offset',Array.from({length:link.len-link.r+link.l+1},(_,i)=>i+' m'),link.offset,v=>update({offset:v}))
 }
 for(let [label,fn] of [['Stack copy',()=>{
  if(!spans(r)&&p.rooms.length<48){
   let copy={...structuredClone(r),level:(floor+1)%3,name:r.name+' copy',edges:{},props:[]}
   const target=p.rooms.find(a=>onFloor(a,copy.level))
   if(target)copy.elevation=landing(target,copy.level)
   else copy.elevation=Math.round((elevation(r)+(floor===2?-8:Math.max(4,height(r)+.2)))*100)/100
   delete copy.uid;sel=p.rooms.length;p.rooms.push(copy)
  }
 }],['Clear objects',()=>{r.pillars=[];r.props=[]}],['Set start',()=>{p.rooms.unshift(...p.rooms.splice(sel,1));sel=0}],['Delete',()=>{if(p.rooms.length>1){p.rooms.splice(sel,1);sel=0}}]]){
  let b=document.createElement('button');b.textContent=label;b.onclick=()=>{record();fn();refresh()};f.append(b)
 }
 msg(g.errors[0]||p.rooms.length+' rooms   /   '+g.doors.length+' openings   /   '+g.posts.length+' pillars')
 $('state').textContent=dirty()?'Unsaved edits':'Draft synced'
 draw()
}
function fit(){
 const a=p.rooms,x=Math.min(...a.map(r=>r.x)),z=Math.min(...a.map(r=>r.z)),w=Math.max(...a.map(r=>r.x+r.w))-x,d=Math.max(...a.map(r=>r.z+r.d))-z
 scale=Math.max(1,Math.min(45,(canvas.width-100)/w,(canvas.height-166)/d))
 ox=(canvas.width-scale*w)/2-x*scale;oy=(canvas.height-scale*d)/2-z*scale+10;walk=false;draw()
}
function draw(){
 if(!p)return
 $('scene').hidden=!walk;canvas.hidden=walk
 $('floor').textContent='Level '+(floor+1)
 $('place').classList.toggle('on',post)
 for(const [id,v] of [['plan',!walk],['walk',walk],['post',post&&!walk]])$(id).classList.toggle('on',v)
 $('help').textContent=walk?'WASD move / Drag to look / E call or ride lift / Esc plan':post?'Click to place or remove at cell center':'Drag rooms / Corner to resize / Wheel to zoom / 1 m grid'
 geometryHelp()
 if(mode==='light')$('help').textContent='Click to toggle fixtures / Cancel to leave this tool'
 for(let [id,t] of [['lamp','light'],['solid','solid']])$(id).classList.toggle('on',mode===t)
 const W=canvas.width,H=canvas.height
 c.clearRect(0,0,W,H)
 if(walk)return render(W,H)
 c.save();c.translate(ox,oy);c.scale(scale,scale)
 function line(x,z,u,v,color,width){c.beginPath();c.moveTo(x,z);c.lineTo(u,v);c.strokeStyle=color;c.lineWidth=width/scale;c.stroke()}
 for(let i=1;i<=111;i++){
  let col=i%5?'#1c2633':'#2a384c'
  line(i,1,i,111,col,1);line(1,i,111,i,col,1)
 }
 let tint=colors[p.style]
 p.rooms.forEach(({x,z,w,d,name},i)=>{
  if(!onFloor(p.rooms[i],floor)){c.strokeStyle='#3f5166';c.lineWidth=1/scale;c.strokeRect(x,z,w,d);return}
  let a=p.rooms[i];if(a.kind)name+=' / '+(ramp(a)&&a.flight===2?kinds[a.kind].replace('Ramp','Stairs'):kinds[a.kind])
  c.fillStyle=i===sel?tint+'44':'#344c65aa';c.fillRect(x,z,w,d)
  if(ramp(a)){
   let dx=[0,1,-1,0,0][a.kind],dz=[0,0,0,1,-1][a.kind],cx=x+w/2,cz=z+d/2
   let ex=cx+dx*w*.4,ez=cz+dz*d*.4
   line(cx-dx*w*.4,cz-dz*d*.4,ex,ez,'#ffaa53',2)
   for(let s of [-1,1])line(ex,ez,ex-dx+s*dz*.6,ez-dz+s*dx*.6,'#ffaa53',2)
  }
  if(a.kind===6||a.kind>=8){
   c.fillStyle='#5bbcff44';c.fillRect(x,z,w,d)
  }
  c.fillStyle=i===sel?tint:'#deeaf8';c.textAlign='center';c.font='600 '+14/scale+'px Segoe UI'
  c.fillText((i?'':'★ ')+name,x+w/2,z+d/2,(w-.6))
  if(d*scale>60){c.font=12/scale+'px Consolas';c.fillText(w+' × '+d+' m',x+w/2,z+d/2+17/scale,w-.5)}
 })
 for(let [x,z,u,v,h,i,f] of g.walls)if(f===floor)line(x,z,u,v,i===sel?tint:'#9eb7d0',3)
 for(let {vertical,line:a,l,r,f,door} of g.doors)if(f===floor)vertical?line(a,l,a,r,door?'#ffbc78':tint,door?4:1):line(l,a,r,a,door?'#ffbc78':tint,door?4:1)
 c.fillStyle='#ffcc88'
 for(let {i,x,z,hx,hz,id,turn} of g.objects)if(onFloor(p.rooms[i],floor)){
  c.fillStyle=id===-2?'#68efcb':id<=-3?'#ff737a':id===-1?'#ffcc88':'#91bbeb'
  c.fillRect(x-hx,z-hz,2*hx,2*hz)
  if(id!==-1){c.fillStyle='#101723';c.font=11/scale+'px Consolas';c.fillText(id<0?['S','G','O','R','G+','N','C','E','+','A','S'+(turn+1)][-id-2]:models[id-3].slice(0,3),x,z+.15,hx*2)
  line(x,z,x+.45*Math.sin(turn*Math.PI/2),z+.45*Math.cos(turn*Math.PI/2),'white',1)}
 }
 let {x,z,w,d}=room();c.fillStyle=tint;c.fillRect(x+w-6/scale,z+d-6/scale,12/scale,12/scale)
 planDetails();drawInspection();c.restore()
}
function point(e){return [(e.offsetX-ox)/scale,(e.offsetY-oy)/scale]}
canvas.onpointerdown=e=>{
 if(!p)return
 if(mode)return toolClick(e)
 canvas.setPointerCapture(e.pointerId)
 const [x,z]=point(e),r=room()
 drag={mx:e.clientX,my:e.clientY,ox,oy}
 if(walk){drag.pitch=cam.pitch;drag.turn=cam.a;return}
 let resize=Math.hypot(x-r.x-r.w,z-r.z-r.d)*scale<11&&!post
 let i=resize?sel:p.rooms.findLastIndex(a=>onFloor(a,floor)&&x>=a.x&&x<a.x+a.w&&z>=a.z&&z<a.z+a.d)
 if(i<0)return
 if(e.ctrlKey&&!post){
  drag=null
  if(!grouped.size)grouped.add(room())
  if(grouped.has(p.rooms[i]))grouped.delete(p.rooms[i]);else grouped.add(p.rooms[i])
  draw();return
 }
 if(!grouped.has(p.rooms[i])||resize)grouped.clear()
 sel=i;let a=room()
 if(post){
  if(spans(a)||a.kind>=8){drag=null;refresh();return msg('Place objects in a room, landing or outdoor area')}
  record();let u=Math.floor(x)-a.x,v=Math.floor(z)-a.z,j=a.pillars.findIndex(([b,d])=>b===u&&d===v)
  let k=a.props?.findIndex(([b,d])=>b===u&&d===v)??-1
  if(j>=0)a.pillars.splice(j,1)
  else if(k>=0)a.props.splice(k,1)
  else if(+$('model').value===-1)a.pillars.push([u,v])
  else (a.props??=[]).push([u,v,+$('model').value,+$('turn').value])
  drag=null
 }else Object.assign(drag,{resize,r:{...a},group:Array.from(grouped,r=>[r,r.x,r.z])})
 refresh()
}
canvas.onpointermove=e=>{
 if(!drag)return trackOutline(e)
 if(drag.shape)return moveShape(e)
 let dx=e.clientX-drag.mx,dz=e.clientY-drag.my
 if(drag.extrude)return extrudeShape(dz)
 if(walk){cam.pitch=clamp(drag.pitch-dz*.005,-1.4,1.4);cam.a=drag.turn+dx*.007;draw();return}
 if(!drag.r){ox=drag.ox+dx;oy=drag.oy+dz;draw();return}
 dx=Math.round(dx/scale);dz=Math.round(dz/scale)
 if(!drag.changed){if(!dx&&!dz)return;record();drag.changed=true}
 let a=room(),r=drag.r
 if(drag.resize){a.w=r.kind===9?1:clamp(r.w+dx,3,111-r.x);a.d=r.kind===8?1:clamp(r.d+dz,3,111-r.z)}
 else if(drag.group?.length){
  for(const [o,x,z] of drag.group){dx=clamp(dx,1-x,111-x-o.w);dz=clamp(dz,1-z,111-z-o.d)}
  for(const [o,x,z] of drag.group){o.x=x+dx;o.z=z+dz}
 }
 else{a.x=clamp(r.x+dx,1,111-r.w);a.z=clamp(r.z+dz,1,111-r.d)}
 refresh()
}
canvas.onlostpointercapture=()=>drag=null
canvas.onwheel=e=>{
 e.preventDefault();if(walk)return
 let [x,z]=point(e);scale=clamp(scale*Math.exp(-e.deltaY*.001),1,240)
 ox=e.offsetX-x*scale;oy=e.offsetY-z*scale;draw()
}
$('add').onclick=()=>{
 if(p.rooms.length>=48)return msg('48 room limit')
 const r=room()
 for(let anchor of [r,...p.rooms.filter(a=>a!==r)]){
 if(!onFloor(anchor,floor))continue
 const spots=[]
 for(let j=-6;j<=anchor.d-2;j++)spots.push([anchor.x+anchor.w,anchor.z+j],[anchor.x-8,anchor.z+j])
 for(let j=-6;j<=anchor.w-2;j++)spots.push([anchor.x+j,anchor.z+anchor.d],[anchor.x+j,anchor.z-8])
 const distance=([x,z])=>Math.hypot(x+4-anchor.x-anchor.w/2,z+4-anchor.z-anchor.d/2)
 for(let [x,z] of spots.sort((a,b)=>distance(a)-distance(b))){
  if(x<1||z<1||x>103||z>103||p.rooms.some(a=>onFloor(a,floor)&&x<a.x+a.w&&x+8>a.x&&z<a.z+a.d&&z+8>a.z))continue
  record();sel=p.rooms.length;p.rooms.push({level:floor,elevation:landing(anchor,floor),name:'Room '+(sel+1),x,z,w:8,d:8,h:4,pillars:[]});refresh();fit();return
 }
 }
 msg('No free space for an 8 × 8 extension')
}
$('blank').onclick=()=>{record();p.rooms=[{name:'Entrance',x:50,z:50,w:12,d:12,h:4,pillars:[]}];sel=0;refresh();fit()}
$('rooms').onchange=e=>{sel=+e.target.value;refresh()}
for(let i=1;i<=6;i++)$('width').add(new Option(i+' m',i))
$('width').onchange=e=>{record();p.width=+e.target.value;refresh()}
$('style').onchange=e=>{record();p.style=e.target.selectedIndex;for(let a of p.rooms){if(a.theme>=variantCount(p.style))a.theme=0;if(a.surfaces)a.surfaces=a.surfaces.map(v=>v>=variantCount(p.style)?-1:v)}refresh()}
$('undo').onclick=()=>historyMove(past,future)
$('redo').onclick=()=>historyMove(future,past)
$('post').onclick=()=>{cancelTool();walk=false;post=!post;draw()}
$('fit').onclick=fit
$('plan').onclick=()=>{cancelTool();walk=post=false;draw()}


for(let [i,name] of [[-1,'Pillar'],[-2,'Player spawn'],[-3,'Guard pad'],[-4,'Objective position'],[-5,'Reinforcement'],[-6,'Guaranteed guard'],[-7,'Navigation pad'],[-8,'Checkpoint'],[-9,'Extraction'],[-10,'Shield zone'],[-11,'Ammo zone'],[-12,'Door switch'],...models.map((m,i)=>[i+3,m])])$('model').add(new Option(name,i))
for(let i=0;i<4;i++)$('turn').add(new Option(i*90+' deg',i))
$('model').onchange=$('turn').onchange=()=>{cancelTool();walk=false;post=true;draw()}
$('place').onclick=$('post').onclick
$('blowdown').onclick=()=>loadClub(blowdown,'Blowdown','Follow blue stairs up to the pressure main or take the green drain bypass.')
$('nightline').onclick=()=>loadClub(nightline,'Nightline','Grand stair for the dress circle, stage right for lighting control.')
$('velvet3').onclick=()=>loadClub(velvetThree,'Velvet Vice III','Take the west stairs to VIP or the east stairs to the sound desk.')
$('velvet2').onclick=()=>loadClub(velvetTwo,'Velvet Vice II','Follow the VIP promenade to the balcony above valet parking.')
$('velvet').onclick=()=>loadClub(velvet,'Velvet Vice','West stairs to VIP, east stairs to backstage.')
$('lastcall').onclick=()=>loadClub(lastCall,'Last Call','Red stairs west, blue ramp east, express lift north.')
function loadClub(make,name,hint){
 if(!p||!base)return msg('Draft unavailable. Start Map Studio.cmd and refresh the page.')
 if(busy)return msg('An editor action is running. Try loading the map again when it finishes.')
 try{
  const next=make(),check=layout(next)
  if(check.errors.length)throw Error(check.errors[0])
  record();cancelTool();post=false;p=next;sel=floor=0;refresh();fit()
  $('title').value=next.name
  msg(name+' loaded / '+p.rooms.length+' rooms / '+hint)
 }catch(e){msg('Could not load '+name+': '+e.message)}
}
$('relay').onclick=()=>{
 if(!p||busy)return
 record();cancelTool();post=false;p=relay();sel=floor=0;refresh();fit()
 msg('Relay / East lift: E to call or ride in Walk 3D / West and south ramps')
}
$('demo').onclick=()=>{record();p=arena();sel=floor=0;refresh();fit()}
$('floor').onclick=()=>{
 for(let step=1;step<=2;step++){
  const next=(floor+step)%3,i=onFloor(room(),next)?sel:p.rooms.findIndex(r=>onFloor(r,next))
  if(i>=0){floor=next;sel=i;refresh();return}
 }
 msg('Use Stack copy or change a room level first')
}

$('scene').onpointermove=canvas.onpointermove
$('scene').onlostpointercapture=canvas.onlostpointercapture

// Add a complete pair of lift stops against an existing stacked wall.
$('quickLift').onclick=()=>{
 let a=room()
 if(p.rooms.length>=48||spans(a)||a.kind>=8)return msg('Select a regular stacked room')
 for(let side=0;side<4;side++){
  let length=side<2?a.d:a.w
  for(let j=0;j<=length-4;j++){
   let x=[a.x+a.w,a.x-4,a.x+j,a.x+j][side],z=[a.z+j,a.z+j,a.z+a.d,a.z-4][side]
   if(x<1||z<1||x>107||z>107||p.rooms.some(b=>b.x<x+4&&b.x+b.w>x&&b.z<z+4&&b.z+b.d>z))continue
   const lift={level:floor===2||floor===1&&p.rooms.some(b=>b.level===2&&b.x===a.x&&b.z===a.z)?1:0,name:'Lift '+(p.rooms.length+1),x,z,w:4,d:4,h:4,kind:5,side,pillars:[]}
   const candidate=layout({...p,rooms:[...p.rooms,lift]})
   let stops=candidate.doors.filter(d=>d.i===p.rooms.length||d.j===p.rooms.length)
   if(stops.length!==2||stops.some(d=>d.len!==4)||p.rooms.filter(b=>b.kind===5).length>=4)continue
   for(const d of stops){
    const other=p.rooms[d.i===p.rooms.length?d.j:d.i]
    lift[d.f===lift.level?'elevation':'upper']=landing(other,d.f)
   }
   record();sel=p.rooms.length;p.rooms.push(lift);refresh();fit();return
  }
 }
 msg('Need two stacked rooms sharing 4 m of clear exterior wall and a free lift slot')
}

$('spawnRules').onchange=()=>{record();p.authored=!!$('spawnRules').selectedIndex;refresh()}

$('sky').onchange=()=>{record();p.sky=$('sky').selectedIndex;refresh()}
