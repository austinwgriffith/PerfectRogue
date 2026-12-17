const dims=[[50,50,100],[50,50,100],[50,50,100],[100,208,166],[100,227,135],[58,58,116],[35,35,88],[49,53,98],[40,80,60],[88,38,75],[102,56,98],[117,70,76],[91,51,90],[93,56,82],[84,50,270],[92,33,58],[25,23,152],[57,54,124],[120,21,184],[92,54,144],[146,328,124],[175,488,175],[150,250,200],[92,100,112],[247,464,413],[487,487,305],[320,403,383],[92,150,400],[97,350,300],[399,382,764],[85,102,90],[40,40,134],[41,35,162],[46,44,94],[37,38,220],[117,112,110],[37,38,148],[55,56,100],[22,35,76]]
const variantCount=style=>style===4?9:6
const kinds=['Room','Ramp east','Ramp west','Ramp south','Ramp north','Lift','Glass deck','Open sky','Window N/S','Window E/W']
const models=['Taxi','Police car','Borg crate','Barrel','Hover crate','Trolley','Desk','Sofa','Stone desk','Table','Lab table','Cabinet','Coffee table','Rubber plant','Spider plant','Divider','Dumpster','Limo','Hover car','Hover cab','Hover bike','Jump ship','Saucer','Shuttle','Rock A','Rock B','Dish','Bed','Lamp','Chair','Armchair','Villa bot','Roof vent','Office chair','Red chair','Toilet']
const spans=r=>r.kind>=1&&r.kind<=6
const ramp=r=>r.kind>=1&&r.kind<=4
const onFloor=(r,f)=>f===(r.level||0)||(spans(r)&&f===(r.level||0)+1)
const elevation=r=>r.elevation??4*(r.level||0)
const upper=r=>r.upper??(elevation(r)+4)
const landing=(r,f)=>spans(r)&&f>(r.level||0)?upper(r):elevation(r)
const height=r=>(spans(r)?upper(r)-elevation(r):0)+(r.clearance??(spans(r)||r.h===4?3.8:r.h))
const cmY=(r,f=0)=>Math.round(landing(r,f)*100)
const partTop=(r,f)=>spans(r)&&f===(r.level||0)?upper(r):elevation(r)+height(r)
function surface(r,x,z,f){
 if(!ramp(r))return landing(r,f)
 let t=r.kind<=2?(x-r.x)/r.w:(z-r.z)/r.d
 return elevation(r)+(upper(r)-elevation(r))*(r.kind%2?t:1-t)
}
function layout({rooms,style,width,sky=0},camera){
 const doors=[],posts=[],walls=[],errors=[],objects=[],links=[]
 const check=(x,max)=>{if(!Number.isInteger(x)||x<0||x>max)throw Error('Invalid project value');return x}
 check(sky,6);check(style,7);check(width,6)
 if(!width||!Array.isArray(rooms)||rooms.length>48)throw Error('Invalid project')
 function edge(r,side,f){
  if(!onFloor(r,f))return false
  if(r.kind===5)return side===(r.side||0)
  if(!ramp(r))return onFloor(r,f)
  return side===((r.kind-1)^(f-(r.level||0)))
 }
 const rows=rooms.map((a,i)=>{
  const {name,x,z,w,d,h,pillars,level=0,kind=0,type=0,theme=0,side=0,props=[]}=a
  check(level,spans(a)?1:2);check(kind,9);check(type,3);check(theme,8);check(side,3)
  if(theme>=variantCount(style))errors.push(name+' needs a supported material variant')
  if(typeof name!='string'||![x,z,w,d].every(Number.isInteger)||!Number.isFinite(h)||!Array.isArray(pillars)||!Array.isArray(props))throw Error('Invalid room')
  if(x<1||z<1||w<(kind===9?1:3)||d<(kind===8?1:3)||x+w>111||z+d>111||h<2||h>640||Math.abs(100*h-Math.round(100*h))>1e-7)errors.push(name+' outside limits')
  if(kind>=8&&(!i||props.length||pillars.length||(kind===8?d:w)!==1))errors.push(name+' needs an empty 1 m window strip')
  if(spans(a)&&(props.length||pillars.length||!i))errors.push(name+' must span adjacent floors, empty and not the start')
  if(ramp(a)&&(kind<3?w:d)<8)errors.push(name+' needs 8 m of ramp length')
  if(kind===5&&(w!==4||d!==4))errors.push(name+' must be 4 x 4 m')
  for(let [u,v,id=-1,turn=0] of [...pillars,...props]){
   check(turn,3)
   if(!Number.isInteger(id)||id< -12||id>38||(id>=0&&id<3))throw Error('Invalid object')
   const [sx,sz,H]=id<0?id===-1?[54,54,height(a)*100]:[30,30,10]:dims[id]
   const hx=(turn%2?sz:sx)/100,hz=(turn%2?sx:sz)/100
   if(!Number.isInteger(u)||!Number.isInteger(v)||u+.5<hx+.1||v+.5<hz+.1||u+.5+hx+.1>w||v+.5+hz+.1>d)errors.push(name+' object outside room')
   const X=x+u+.5,Z=z+v+.5
   if(objects.some(o=>o.i===i&&Math.abs(o.x-X)<hx+o.hx+.1&&Math.abs(o.z-Z)<hz+o.hz+.1))errors.push(name+' objects overlap')
   objects.push({i,x:X,z:Z,hx,hz,h:H/100,id,turn})
   if(id>=-3||id===-7)posts.push([i,x+u,z+v,id,turn])
  }
  rooms.forEach((b,j)=>{
   if(i===j)return
   let X=Math.max(x,b.x),Z=Math.max(z,b.z),W=Math.min(x+w,b.x+b.w)-X,D=Math.min(z+d,b.z+b.d)-Z
   if(i<j&&W>0&&D>0){
    const lower=elevation(a)<elevation(b)?a:b
    if(level===(b.level||0)||Math.abs(cmY(a)-cmY(b))<Math.round(height(lower)*100)||lower.kind===7)errors.push(name+' overlaps '+b.name)
   }
   let vertical=x+w===b.x,len=vertical?D:W,s=vertical?1:3
   if(!(vertical||z+d===b.z)||len<2) return
   for(let f of [0,1,2]){
    if(!edge(a,s,f)||!edge(b,s-1,f))continue
    const pane=kind>=8||b.kind>=8
    const lift=kind===5||b.kind===5
    if((spans(a)||kind>=8)&&(spans(b)||b.kind>=8)){errors.push('Separate vertical features with a landing');continue}
    const key=(a.uid||name)+'/'+(b.uid||b.name)+'/'+f
    const opt=a.edges?.[key]||{},mode=check(opt.mode??0,2)
    if((mode!==2||pane||lift)&&cmY(a,f)!==cmY(b,f))errors.push(name+' and '+b.name+' need matching landing heights or a wall')
    let size=Math.min(check(opt.width??0,12)||width,len)
    if(pane){size=len;const strip=kind>=8?a:b;if(len!==(vertical?strip.d:strip.w))errors.push('Window must fit between two rooms')}
    if(lift){size=4;if(len!==4)errors.push('Lift requires a full-width landing')}
    let offset=lift?0:Math.min(check(opt.offset??Math.floor((len-size)/2),110),len-size)
    let l=(vertical?Z:X)+offset
    const link={i,j,vertical,line:vertical?b.x:b.z,l,r:l+size,f,key,len,offset,mode,lift,pane,locked:mode===1?check(Number(opt.locked||0),5):0,door:lift?2+f-((kind===5?a:b).level||0):mode===1?1:0,ledge:(lift||kind===6||b.kind===6)&&f>((spans(a)?a:b).level||0)?1:0}
    if(!f&&((a.walkout&&kind===6&&(b.kind===7||b.balconies))||(b.walkout&&b.kind===6&&(kind===7||a.balconies))))link.walkout=true
    links.push(link)
    if(lift||pane||mode!==2)doors.push(link)
   }
  })
  const y=cmY(a),end=spans(a)?cmY(a,level+1):y,roof=y+Math.round(height(a)*100)
  if(![a.elevation,a.clearance,a.upper].every(v=>v===undefined||Number.isFinite(v)&&Math.abs(v*100-Math.round(v*100))<1e-7)||y< -32000||roof>32000||roof-end<200||spans(a)&&end<=y)errors.push(name+' needs valid centimetre heights, ascending stops and 2 m headroom')
  return [x,z,w,d,level,kind,type,theme,side,y,end,roof]
 })
 const graph=new Map()
 const node=(i,f)=>3*i+f
 function join(a,b){if(!graph.has(a))graph.set(a,[]);graph.get(a).push(b)}
 rooms.forEach((a,i)=>{
  let {x,z,w,d}=a
  for(let f of [0,1,2]){
   if(!onFloor(a,f))continue
   let n=node(i,f);join(n,n)
   const adj=doors.filter(p=>p.f===f&&(p.i===i||p.j===i))
   if(a.kind>=8&&adj.length!==2)errors.push(a.name+' needs rooms on both sides')
   if(ramp(a)||a.kind===5){
    if(adj.length!==1)errors.push(a.name+' needs one landing per floor')
    join(n,node(i,2*(a.level||0)+1-f))
   }
   for(let p of adj)if(!p.pane)join(n,node(p.i===i?p.j:p.i,f))
   for(let [vertical,line,start,end] of [[true,x,z,z+d],[true,x+w,z,z+d],[false,z,x,x+w],[false,z+d,x,x+w]]){
    function segment(b,e){if(e>b)walls.push(vertical?[line,b,line,e,height(a),i,f]:[b,line,e,line,height(a),i,f])}
    // A tall portal onto a raised outdoor slab spans both floors.
    const openings=f===1&&a.walkout?adj.concat(doors.filter(d=>d.walkout&&(d.i===i||d.j===i))):adj
    for(let p of openings.filter(p=>p.vertical===vertical&&p.line===line).sort((a,b)=>a.l-b.l)){segment(start,p.l);start=p.r}
    segment(start,end)
   }
  }
 })
 rooms.forEach((a,i)=>{if(a.kind>=8)graph.delete(node(i,a.level||0))})
 const seen=new Set([rooms[0]?.level||0])
 for(let a of seen)for(let b of graph.get(a)||[])seen.add(b)
 if(!rooms.length||seen.size!==graph.size)errors.push('Connect all levels and rooms with openings, lifts or ramps')
 if(rooms.filter(a=>a.kind===5).length>4)errors.push('Four lift limit')
 if(doors.length>1200)errors.push('Too many openings')
 if(objects.length>400)errors.push('400 object limit')
 if(objects.filter(o=>o.id===-9).length>1)errors.push('Choose one extraction point')
 if(objects.filter(o=>o.id===-8).length>15)errors.push('15 checkpoint limit')
 if(objects.filter(o=>o.id<=-8).length+doors.filter(d=>d.locked).length>128)errors.push('128 mission event limit')
 for(const d of doors)if(d.locked>=2&&!objects.some(o=>o.id===-12&&o.turn===d.locked-2))errors.push('Add switch '+(d.locked-1)+' for '+d.key)
 if(posts.length>400)errors.push('400 object limit')
 const detail=(typeof module==='undefined'?details:require('./detail'))(rooms,style,errors,objects)
 const start=[-1]
 if(camera){
  const {x,y,z,a,i}=camera,r=rooms[i]
  if(!r||![x,y,z,a].every(Number.isFinite)||!Number.isInteger(i)||x<=r.x||x>=r.x+r.w||z<=r.z||z>=r.z+r.d||y< -320||y>320||r.kind>=5&&r.kind!==7)throw Error('Stand on a floor or ramp in Walk 3D first')
  start.splice(0,1,i,Math.round((x-56)*100),Math.round(y*100),Math.round((z-56)*100),Math.round(90-a*180/Math.PI)%360)
 }
 return {routes:detail.routes,ladders:detail.ladders,shapes:detail.shapes,doors,walls,posts,objects,links,errors,input:[[rooms.length,style,doors.length,posts.length],...rows,...doors.map(p=>[p.i,p.j,p.l,p.r,p.ledge,p.door]),...posts,...detail.rows,start].map(r=>r.join(' ')).join('\n')+'\n'}
}
if(typeof module!='undefined')module.exports=Object.assign(layout,{cmY,height,elevation,upper,landing})

// Recover rectangular floor envelopes from native, big-endian collision tiles.
// An authored JSON project is preferred for a lossless round trip.
function recoverPlan(buffer){
 const view=new DataView(buffer),word=pos=>view.getUint32(pos),rooms=[],walls=[]
 const n=word(0)-1
 if(n<1||n>48)throw Error('Import supports 1 to 48 native rooms')
 for(let i=0;i<n;i++){
  const floors=[],sides=[]
  for(let pos=word(8+4*i),end=word(12+4*i);pos<end;){
   const count=view.getUint8(pos+1),flags=view.getUint16(pos+2)
   if(view.getUint8(pos)!==0||count<3||count>15||pos+14+6*count>end)throw Error('Unsupported collision record in room '+(i+1))
   const pts=Array.from({length:count},(_,j)=>[0,2,4].map(k=>view.getInt16(pos+14+j*6+k)))
   if(flags&4)sides.push(pts)
   if(count===4&&(flags&3))floors.push(pts)
   pos+=14+6*count
  }
  if(!floors.length)throw Error('Room '+(i+1)+' has no rectangular floor')
  const ps=floors.flat(),min=k=>Math.min(...ps.map(p=>p[k])),max=k=>Math.max(...ps.map(p=>p[k]))
  const x=56+min(0)/100,z=56+min(2)/100,w=(max(0)-min(0))/100,d=(max(2)-min(2))/100
  const level=Math.max(0,Math.min(2,Math.round(min(1)/400)))
  let kind=0
  if(floors[0][1][1]!==floors[0][0][1])kind=floors[0][1][1]>floors[0][0][1]?3:4
  else if(floors[0][3][1]!==floors[0][0][1])kind=floors[0][3][1]>floors[0][0][1]?1:2
  else if(w===1)kind=9
  else if(d===1)kind=8
  if(![x,z,w,d].every(Number.isInteger)||level<0||level>2||x<1||z<1||x+w>111||z+d>111)throw Error('Room '+(i+1)+' is outside the Studio metre grid')
  const top=Math.max(min(1),...sides.flat().map(p=>p[1]))
  const h=Math.max(3,Math.min(10,Math.round((top-min(1))/100)||4))
  rooms.push({name:'Imported '+(i+1),x,z,w,d,level,kind,h,elevation:min(1)/100,...(kind>=1&&kind<=4?{upper:max(1)/100}:{clearance:Math.max(2,(top-min(1))/100)}),pillars:[],edges:{}})
  walls.push(sides)
 }
 const result={name:'Recovered layout',style:0,width:3,rooms}
 for(const edge of layout(result).links){
  if(edge.pane)continue
  const a=rooms[edge.i],b=rooms[edge.j],begin=edge.vertical?Math.max(a.z,b.z):Math.max(a.x,b.x)
  let best=0,offset=0,run=0
  for(let k=0;k<edge.len;k++){
   const pos=[(edge.line-56)*100,cmY(a,edge.f)+150,(begin+k+.5-56)*100]
   if(!edge.vertical)pos.reverse()
   const blocked=walls[edge.i].some(pts=>pos.every((v,j)=>pts.some(p=>p[j]<=v)&&pts.some(p=>p[j]>=v)))
   run=blocked?0:run+1
   if(run>best){best=run;offset=k+1-run}
  }
  a.edges[edge.key]=best?{mode:0,width:Math.min(12,best),offset}:{mode:2}
 }
 return result
}
if(typeof module!=='undefined')module.exports.recoverPlan=recoverPlan
