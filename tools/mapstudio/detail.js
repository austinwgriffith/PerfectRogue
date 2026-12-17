const roomHeight=typeof module==='undefined'?r=>height(r):r=>require('./layout').height(r)
function cross(a,b,c){return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])}
function inside(s,x,z){
 return s.tris.some(t=>t.every((v,j)=>cross(s.points[v],s.points[t[(j+1)%3]],[x,z])>=0))
}
function triangulate(points){
 const n=points.length
 if(n<3||n>32)throw Error('Draw 3 to 32 corners')
 const next=i=>(i+1)%n
 let area=0
 for(let i=0;i<n;i++){
  const a=points[i],b=points[next(i)]
  area+=cross([0,0],a,b)
  if(!cross(a,b,points[next(next(i))]))throw Error('Remove straight or repeated corners')
  for(let j=i+1;j<n;j++){
   if(j===next(i)||next(j)===i)continue
   let c=points[j],d=points[next(j)]
   if([0,1].some(k=>Math.max(a[k],b[k])<Math.min(c[k],d[k])||Math.max(c[k],d[k])<Math.min(a[k],b[k])))continue
   if(cross(a,b,c)*cross(a,b,d)<=0&&cross(c,d,a)*cross(c,d,b)<=0)throw Error('Outline crosses itself')
  }
 }
 if(area<0)points.reverse()
 let ids=points.map((_,i)=>i),tris=[]
 while(ids.length>2){
  const ear=ids.findIndex((v,j)=>{
   const n=ids.length,a=ids[(j+n-1)%n],b=ids[(j+1)%n]
   if(cross(points[a],points[v],points[b])<=0)return false
   const t=[a,v,b]
   if(ids.some(i=>!t.includes(i)&&inside({points,tris:[t]},...points[i])))return false
   tris.push(t);return true
  })
  if(ear<0)throw Error('Outline cannot be triangulated')
  ids.splice(ear,1)
 }
 return tris
}

function solidHeight(s,x,z){
 if(!s.slope)return s.high
 const t=((s.slope<=2?x:z)-s.start)/s.span
 return s.bottom+(s.high-s.bottom)*(s.slope%2?t:1-t)
}
function details(rooms,style,errors,objects){
 let settings=[],shapes=[],routes=[],ladders=[]
 let currentRoom=''
 function num(x,min,max){if(!Number.isInteger(x)||x<min||x>max)throw Error('Invalid lighting or geometry value in '+currentRoom+': '+String(x)+' (expected '+min+' to '+max+')');return x}
 rooms.forEach((r,i)=>{
  currentRoom=r.name||String(i+1)
  const {power=100,ambient=-1,reach=0,tint='#ffffff',lights=[],solids=[],surfaces=[-1,-1,-1]}=r
  if(!/^#[0-9a-f]{6}$/i.test(tint)||surfaces.length!==3||!Array.isArray(lights))throw Error('Invalid room settings')
  if(lights.length>12||lights.some(([x,z])=>x<.5||z<.5||x>r.w-.5||z>r.d-.5))errors.push(r.name+' needs at most 12 lights within its ceiling')
  if(lights.length&&(r.kind===7||r.kind>=8))errors.push('Remove ceiling lights from '+r.name)
  const paints=Array.from({length:6},(_,k)=>r.paint?.[k]||null)
  const solidPaint=solids.map(s=>Array.from({length:3},(_,k)=>{
   const value=s.paint?.[k]
   if(!value)return -1
   let index=paints.findIndex((p,i)=>i>=6&&JSON.stringify(p)===JSON.stringify(value))
   return index<0?paints.push(value)-1:index
  }))
  if(paints.length>22)errors.push(r.name+' exceeds 16 distinct solid finishes')
  while(paints.length<22)paints.push(null)
  settings.push([num(power,10,200),num(ambient,-1,100),num(reach,0,1500),...tint.slice(1).match(/../g).map(v=>parseInt(v,16)),...surfaces.map(v=>num(v,-1,style===4?8:5)),lights.length,num(r.flight??0,0,2),...lights.flatMap(([x,z,color='#ffffff',strength=100,radius=0])=>{
   if(!/^#[a-f0-9]{6}$/i.test(color))throw Error('Invalid light color')
   return [num(Math.round(x*100),0,11100),num(Math.round(z*100),0,11100),...color.slice(1).match(/../g).map(c=>parseInt(c,16)),num(strength,0,200),num(radius,0,1500)]
  }),...paints.flatMap(p=>p?[num(p.id,1,160),num(p.scale,25,400),num(p.turn,0,3),num(p.u,-999,999),num(p.v,-999,999)]:[0,100,0,0,0])])
  for(const [index,{points:local,cm=0,base=0,slope=0}] of solids.entries()){

   const coord=v=>{const c=Math.round(v*100);if(Math.abs(c-v*100)>1e-6)throw Error('Snap vertices to centimetres');return num(c,0,11000)}
   const pts=local.map(([x,z])=>[coord(x),coord(z)])
   const tris=triangulate(pts)
   const points=pts.map(([x,z])=>[r.x+x/100,r.z+z/100])
   const ceiling=Math.round(roomHeight(r)*100)
   if(pts.some(([x,z])=>x>r.w*100||z>r.d*100)||cm>=ceiling||base>=(cm||ceiling)||(r.kind&&r.kind!==7))errors.push('Check solid '+(index+1)+' bounds in '+r.name)
   const axis=points.map(p=>p[slope<=2?0:1]),start=Math.min(...axis)
   const s={points,tris,i,index,paint:solidPaint[index],cm:num(cm,0,1000),bottom:num(base,0,1000)/100,high:(cm||ceiling)/100,slope:num(slope,0,4),start,span:Math.max(...axis)-start}
   if(objects.some(o=>o.i===i&&inside(s,o.x,o.z)&&s.bottom<(o.id< -1?1.9:o.h)))errors.push('Object inside solid in '+r.name)
   shapes.push(s)
   const side=solids[index].ladder
   if(side!=null&&side>=0){
    num(side,0,3)
    const xs=points.map(p=>p[0]),zs=points.map(p=>p[1]),along=side<2
    const edge=along?xs:zs,tangent=along?zs:xs
    const line=side%2?Math.max(...edge):Math.min(...edge),at=Math.floor((Math.max(...tangent)+Math.min(...tangent)-.001)/2)
    if(points.length!==4||new Set(xs).size!==2||new Set(zs).size!==2||!Number.isInteger(line)||Math.min(...tangent)>at||Math.max(...tangent)<at+1||slope||base||cm<100||cm>ceiling-190)errors.push('Ladder needs a flat box with a metre-aligned face, 1 m width and 1.9 m headroom in '+r.name)
    ladders.push([+along,side,line,at,i,cm])
   }
  }
 })
 // Elevated route samples are exported as ordinary game pads. Perfect Rogue
 // constructs its live links after checking reachability against collision.
 for(const s of shapes){
  const r=rooms[s.i],ceiling=roomHeight(r)
  if(!s.cm||s.high<.34||s.high+1.9>ceiling&&r.kind!==7)continue
  const ranges=[0,1].map(k=>{const a=s.points.map(p=>p[k]);return [Math.min(...a),Math.max(...a)]})
  const steps=ranges.map(([a,b],k)=>Math.min(12,Math.ceil((b-a)/(s.slope?1.5:2.8))))
  const at=(k,j)=>{const [lo,hi]=ranges[k];return lo+(hi-lo)*(j+.5)/steps[k]}
  for(let j=0;j<steps[0];j++)for(let k=0;k<steps[1];k++){
   const x=at(0,j),z=at(1,k),y=solidHeight(s,x,z)
   if(![[.35,0],[-.35,0],[0,.35],[0,-.35]].every(([a,b])=>inside(s,x+a,z+b)))continue
   if(shapes.some(t=>t!==s&&s.i===t.i&&inside(t,x,z)&&t.bottom<y+1.9&&solidHeight(t,x,z)>y+.02))continue
   routes.push([s.i,Math.round((x-56)*100),Math.round(y*100),Math.round((z-56)*100)])
  }
 }
 if(ladders.length>8)errors.push('Eight ladder limit')
 if(routes.length>512)errors.push('Too many elevated pads')
 if(shapes.length>256)errors.push('256 solid limit')
 const rows=[...settings,[shapes.length],...shapes.map(s=>[s.i,s.points.length,s.cm,Math.round(s.bottom*100),...s.paint,...s.points.flatMap(([x,z])=>[Math.round((x-56)*100),Math.round((z-56)*100),Math.round(solidHeight(s,x,z)*100)]),...s.tris.flat()])]
 rows.push([routes.length],...routes,[ladders.length],...ladders)
 return {rows,shapes,routes,ladders}
}
if(typeof module!='undefined')module.exports=details
