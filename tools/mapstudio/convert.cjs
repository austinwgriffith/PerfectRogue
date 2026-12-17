// Convert compatible rectangular maps to editable Studio rooms. Keep the
// native workspace available for authored geometry that has no room analogue.
const layout=require('./layout')
const models=[32,33,34,134,135,3,226,90,103,70,64,95,98,188,352,358,60,62,104,172,295,83,84,58,133,235,200,307,306,297,366,364,360,241,47,57,349,65,390]
module.exports=function convert(id,rows){
 const get=(type,r)=>rows.filter(q=>q.type===type&&(!r||q.room===r)).map(q=>q.v)
 const pads=get('Pad'),ports=get('Portal'),boxes=get('Room')
 const reject=reason=>{throw Error(reason+'. Continue editing in Native maps.')}
 if(boxes.length>48)reject('The room plan supports 48 rooms')
 const floors=[...new Set(boxes.map(v=>v['Min Y']))].sort((a,b)=>a-b)
 if(floors.length>3)reject('More than three plan layers')
 const rooms=boxes.map((v,i)=>{
  const n=i+1,x=v['Min X'],y=v['Min Y'],z=v['Min Z'],w=(v['Max X']-x)/100,d=(v['Max Z']-z)/100
  if(![x/100,z/100,w,d].every(Number.isInteger)||x< -5500||z< -5500||v['Max X']>5500||v['Max Z']>5500)reject('Room '+n+' falls outside the metre grid')
  const r={name:'Room '+n,x:x/100+56,z:z/100+56,w,d,h:4,elevation:y/100,level:floors.indexOf(y),kind:0,pillars:[],props:[],edges:{}}
  const tiles=get('Collision',n),connected=ports.filter(p=>p.From===n||p.To===n)
  const slope=tiles.find(q=>q.Flags&3&&(q.Y1!==q.Y2||q.Y1!==q.Y4)&&q.Y4!=null)
  if(get('Lift',n).length){
   r.kind=5
   const p=connected[0]
   r.side=p.X1===p.X3?(p.X1===x?0:1):(p.Z1===z?2:3)
  }else if(get('Glass',n).length&&w>1&&d>1)r.kind=6
  else if(slope){
   for(const k of [2,4])if(slope['Y'+k]!==slope.Y1){
    const along=slope.X1!==slope['X'+k]?'X':'Z'
    r.kind=(along==='X'?1:3)+Number((slope[along+k]-slope[along+1])*(slope['Y'+k]-slope.Y1)<0)
    break
   }
  }else if(d===1)r.kind=8
  else if(w===1)r.kind=9
  if(r.kind>=1&&r.kind<=6){
   const top=Math.max(...connected.map(p=>p.Y1))
   r.upper=(top>y?top:floors[r.level+1]??y+400)/100
   if(r.level>1)reject('Invalid landing in room '+n)
  }
  r.clearance=Math.max(2,Math.round(v['Max Y']-100*(r.upper??r.elevation))/100)
  const lights=get('Light',n).map(q=>[((q.X1+q.X3)/2-x)/100,((q.Z1+q.Z3)/2-z)/100])
  if(lights.length<=12&&r.kind<8)r.lights=lights.filter(([a,b])=>a>=.5&&b>=.5&&a<=w-.5&&b<=d-.5)
  if(!r.kind){
   for(const t of tiles)if(t.Flags&4&&t.X2-t.X1===108&&t.Z1===t.Z2){
    const a=(t.X1+54-x-50)/100,b=(t.Z1+54-z-50)/100
    if([a,b].every(Number.isInteger)&&a>0&&a<w-1&&b>0&&b<d-1)r.pillars.push([a,b])
   }
   for(const obj of [...get('Spawn',n),...get('Prop',n)]){
    const q=pads[obj.Pad],model=obj.Model==null?-2:models.indexOf(obj.Model)
    if(!q||model!==-2&&model<3)continue
    const a=Math.floor((q.X1-x)/100),b=Math.floor((q.Z1-z)/100)
    const turn=(4+Math.round(Math.atan2(q['Look X'],q['Look Z'])*2/Math.PI))%4
    if(a>=0&&b>=0&&a<w&&b<d)r.props.push([a,b,model,turn])
   }
  }
  return r
 })
 const start=rooms.findIndex(r=>r.props.some(q=>q[2]===-2))
 if(start>0)rooms.unshift(...rooms.splice(start,1))
 const result={name:id,rooms,style:id.startsWith('pipes')?1:id==='meridian'?4:0,width:3}
 for(const edge of layout(result).links){
  if(edge.lift||edge.pane)continue
  const a=rooms[edge.i],b=rooms[edge.j],num=r=>+r.name.slice(5)
  const p=ports.find(p=>p.From===num(a)&&p.To===num(b)||p.To===num(a)&&p.From===num(b))
  if(!p){a.edges[edge.key]={mode:2};continue}
  const axis=edge.vertical?'Z':'X',lo=Math.min(p[axis+1],p[axis+3]),hi=Math.max(p[axis+1],p[axis+3])
  const door=get('Door').some(d=>{
   const q=pads[d.Pad]
   return q&&Math.abs(q[edge.vertical?'X1':'Z1']-(edge.line-56)*100)<20&&q[axis+1]>=lo&&q[axis+1]<=hi&&Math.abs(q.Y1-p.Y1)<250
  })
  const offset=56+lo/100-(edge.vertical?Math.max(a.z,b.z):Math.max(a.x,b.x))
  a.edges[edge.key]={mode:door?1:0,width:Math.max(1,Math.min(12,Math.round((hi-lo)/100))),offset:Math.max(0,Math.round(offset))}
 }
 return result
}
