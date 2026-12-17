function arena(){
 const rooms=[]
 function add(name,x,z,w,d,level,kind=0,theme=0,props=[]){
  const room={name,x,z,w,d,level,kind,theme,h:4,props,pillars:[]}
  rooms.push(room);return room
 }
 for(let f of [0,1]){
  let suffix=f?' II':' I'
  const n=add('Concourse'+suffix,42,40,24,9,f,0,f?2:1,[[4,2,16],[19,2,16],[9,2,9],[14,2,9],[2,4,f?-3:-2,1]])
  n.pillars=[[6,5],[17,5]]
  add('Gallery'+suffix,42,61,24,9,f,0,f?3:2,[[4,5,5],[19,5,5],[9,5,10],[14,5,10],[21,3,-3,3]])
  add('West lab'+suffix,42,49,7,12,f,0,3,[[1,3,13,1],[1,8,14,1]]).type=3
  add('East stores'+suffix,59,49,7,12,f,0,1,[[4,2,5],[4,5,6],[4,9,5]]).type=2
  add('West lobby'+suffix,38,43,4,6,f)
  add('West landing'+suffix,38,61,4,6,f)
 }
 add('Skywalk',49,49,10,12,0,6)
 add('West ascent',38,49,4,12,0,3)
 add('East lift',66,42,4,4,0,5)
 add('Observation window',50,70,7,1,1,8)
 add('Roof terrace',48,71,9,7,1,7,2,[[1,4,16],[6,4,17]])
 add('Access hall',57,70,9,8,1,0,1,[[5,4,33]])
 Object.assign(rooms[0],{power:125,tint:'#cdeaff',reach:430,surfaces:[2,1,0],
  lights:[[3,3],[9,4],[15,4],[21,3]],solids:[
   {points:[[7,6],[8,5],[10,5],[10,6],[8,6.5]],cm:105},
   {points:[[14,5],[16,5],[17,6],[16,6.5],[14,6]],cm:105}]})
 Object.assign(rooms[7],{tint:'#ffd2a3',power:118,ambient:32})
 rooms[0].edges={'Concourse I/West lab I/0':{mode:1,width:2}}
 return {style:0,width:3,rooms}
}
if(typeof module!='undefined')module.exports=arena

// Relay template. Each load creates an independent editable project.
function relay(){
const rooms=[]
const blue='#91dfff',gold='#ffb075',white='#e2eaff',mint='#84ffdc'
function room(name,x,z,w,d,level,theme,tint,kind=0){
 const a={name,x,z,w,d,h:4,level,theme,tint,kind,pillars:[],props:[],power:120,reach:320,edges:{}}
 rooms.push(a);return a
}
function link(a,b,width,offset,f= Math.max(a.level,b.level),mode=0){
 a.edges[a.name+'/'+b.name+'/'+f]={width,offset,mode}
}
function solid(r,cm,...points){(r.solids??=[]).push({cm,points})}
const bay=room('South gate',51,58,6,7,0,1,blue)
const glass=room('Lens',51,52,6,6,0,2,white,6)
glass.lights=[[1,1],[5,1],[1,5],[5,5]];glass.reach=520
for(let f=0;f<2;f++){
 const sw=room(f?'Amber turn':'Pump room',45,58,6,7,f,f?4:0,gold)
 const s=f?room('High rail',51,58,6,5,1,3,blue):bay
 const se=room(f?'Relay control':'Cache',57,58,7,7,f,f?1:4,blue)
 const e=room(f?'Lift upper':'Lift lower',57,52,7,6,f,3,mint)
 const ne=room(f?'Switches':'Capacitor',57,45,7,7,f,f?2:1,mint)
 const n=room(f?'North rail':'Receiving',51,f?45:46,6,f?7:6,f,0,white)
 const nw=room(f?'Lookout':'Amber turn-in',45,45,6,7,f,4,gold)
 const w=room(f?'Cable run':'Transformer',45,52,6,6,f,f?0:3,gold)
 // Opposing openings are offset; the upper east-west sightline crosses the glass.
 link(nw,n,3,f?3:0);link(n,ne,3,f?0:3)
 link(nw,w,3,f?0:3);link(w,sw,3,f?3:0)
 link(ne,e,3,f?1:3);link(e,se,3,f?3:1)
 link(sw,s,3,f?0:4);link(s,se,3,f?2:0)
 link(w,glass,4,1);link(glass,e,4,1)
 link(n,glass,3,0);link(glass,s,4,1)
 sw.pillars=f?[[2,2]]:[[3,4]]
 nw.pillars=f?[[1,3]]:[[2,2]]
 se.pillars=f?[[4,2]]:[[1,3]]
 ne.pillars=f?[[2,2],[4,4]]:[[4,3]]
 e.lights=[[1,3],[5,1],[5,5]]
 // Two short wing walls frame the lift without obstructing its call zone.
 solid(e,0,[3,0],[4,0],[4,1.5],[3.5,2],[3,1.5])
 solid(e,0,[3,6],[3,4.5],[3.5,4],[4,4.5],[4,6])
 solid(w,105,[.25,2],[1.5,2],[2.25,2.75],[2.25,3.5],[.25,3.5])
 if(f){
  solid(n,0,[4,3],[5,3],[5.75,3.75],[5,4.5],[4,4.5],[3.75,3.75])
  solid(s,95,[.5,.25],[2.5,.25],[2.5,1],[1,1],[.5,.75])
  solid(se,105,[1,4],[3,4],[3.75,4.75],[3,5],[1,5])
  solid(nw,0,[0,0],[2.75,0],[0,2.75])
 }else{
  solid(s,105,[.25,2],[1.5,2],[2,2.5],[2,3.25],[.25,3.25])
  solid(s,105,[4,2.5],[4.5,2],[5.75,2],[5.75,3.25],[4,3.25])
  solid(n,105,[1.5,.25],[4.5,.25],[4.5,1],[3.75,1.75],[2.25,1.75],[1.5,1])
  solid(se,0,[7,7],[4,7],[7,4])
  solid(ne,95,[.25,.25],[2.5,.25],[2.5,1],[1.25,2],[.25,2])
  solid(sw,0,[0,0],[1.75,0],[0,1.75])
 }
 s.props=f?[[1,3,-3,1]]:[[3,5,-2,2]]
 for(const [a,x,z,t] of [[nw,4,1,0],[sw,1,4,1],[ne,5,1,0],[se,5,4,3],[w,3,1,0],[n,1,2,0]])a.props.push([x,z,-3,t])
}
const westLow=room('West foot',41,46,4,4,0,4,gold)
const westHigh=room('West crest',41,60,4,4,1,4,gold)
room('Amber incline',41,50,4,10,0,4,gold,3)
room('South foot',45,65,4,4,0,1,blue)
room('South crest',59,65,5,4,1,1,blue)
room('Blue incline',49,65,10,4,0,1,blue,1)
const lift=room('Express',64,53,4,4,0,3,mint,5)
lift.side=0
return {name:"Relay",style:0,width:3,rooms}
}


function workshop(third=false){
 const rooms=[]
 function add(name,x,z,w,d,h,level=0,kind=0,theme=0){
  const r={name,x,z,w,d,h,level,kind,theme,pillars:[]}
  rooms.push(r);return r
 }
 const hall=add('Bridge hall',47,49,18,14,7)
 hall.props=[[8,11,-2,2]]
 hall.tint='#e0faff';hall.power=135;hall.ambient=38
 const finish=(id,scale=200,turn=0)=>({id,scale,turn,u:0,v:0})
 hall.paint=[finish(28),finish(13),finish(29),finish(29),finish(7),finish(29)]
 hall.lights=[[2,3,'#75faff',140,550],[2,10,'#75faff',130,460],[9,7,'#ffffff',120,400],[16,3,'#ffad68',150,530],[16,10,'#ffad68',150,460]]
 const slab=(x,z,u,v,cm,base=0,slope=0)=>({points:[[x,z],[u,z],[u,v],[x,v]],cm,base,slope})
 hall.solids=[
  slab(3,5,15,7.5,300,265),slab(1,5,3,7.5,300),slab(15,5,17,7.5,300),
  slab(1,7.5,3,13.5,300,0,4),slab(15,.5,17,5,300,0,3),
  slab(4,5,8,5.15,365,300),slab(10,7.35,14,7.5,365,300),
  {points:[[11,10.5],[12.75,8.75],[14,8.75],[14,9.25],[13,9.25],[11.5,10.75]],cm:115},
  ...[5,13].map(x=>({cm:0,points:Array.from({length:12},(_,j)=>[x+Math.round(67*Math.cos(j*Math.PI/6))/100,2.5+Math.round(67*Math.sin(j*Math.PI/6))/100])}))
 ]
 hall.solids[1].ladder=2
 hall.solids[0].paint=[finish(25,150),finish(7,175),finish(29)]
 add('Lower foyer',65,58,5,5,4,0,0,1)
 add('Stairwell',66,49,3,9,4,0,4,1).flight=2
 add('Upper foyer',65,44,5,5,4,1,0,3)
 add('Upper gallery',56,44,9,5,4,1,0,2)
 add('Return slope',48,45,8,3,4,0,1,2).flight=1
 add('West foyer',43,44,5,5,4,0,0,3)
 add('West passage',43,49,4,6,4)
 if(third){
  add('Third flight',58,35,3,9,4,1,4,1).flight=2
  const top=add('Third landing',56,30,8,5,4,2,0,2)
  top.paint=[finish(25,150),finish(13),finish(29),finish(29),finish(7)]
  top.tint='#fff5bc';top.lights=[[2,2,'#ffa260',150,350],[6,2,'#5ddaff',140,300]]
  top.props=[[1,1,-8,0],[6,1,-4,2]]
  hall.props.push([8,12,-9,0],[11,6,-10,0])
  rooms[3].props=[[2,2,-11,0]]
 }
 return {name:'Workshop',style:0,width:3,rooms}
}
if(typeof module!=='undefined')module.exports.workshop=workshop

// Last Call — rooftop club. Local coordinates run west to east, then north to south.
function lastCall(){
 const rooms=[],rose='#ff9ebe',ice='#83daff',gold='#ffd39b',jade='#85ffe0',violet='#c1acff'
 const mat=(index,scale=180,turn=0)=>({id:index+1,scale,turn,u:0,v:0})
 const chrome=129,black=77,neon=120,wood=78,glass=126,foam=96
 function add(name,x,z,w,d,level,tint,floor,wall,kind=0,clearance=3.1){
  const r={name,x:x+41,z:z+46,w,d,h:4,kind,level,elevation:level?3.35:0,clearance,
   tint,power:132,ambient:34,reach:395,theme:0,edges:{},props:[],pillars:[],
   paint:[mat(floor,200),mat(floor===124?127:floor===79||floor===121||floor===123?96:84,220),...Array(4).fill(mat(wall,235))]}
  if(kind&&kind<=6){r.upper=3.35;r.clearance=3.55}
  rooms.push(r);return r
 }
 function link(a,b,width,offset,mode=0){
  a.edges[a.name+'/'+b.name+'/'+Math.max(a.level,b.level)]={width,offset,mode}
 }
 function block(r,cm,side,cap,points,base=0){
  const s={points,cm,base,paint:[mat(cap),mat(side,205),mat(black)]}
  ;(r.solids??=[]).push(s);return s
 }
 function box(r,x,z,w,d,h,side,cap=black,base=0){
  return block(r,h,side,cap,[[x,z],[x+w,z],[x+w,z+d],[x,z+d]],base)
 }
 function column(r,x,z,radius,side){
  const oct=t=>Array.from({length:8},(_,i)=>[x+Math.round(100*t*Math.cos(Math.PI*(i+.5)/4))/100,z+Math.round(100*t*Math.sin(Math.PI*(i+.5)/4))/100])
  block(r,0,side,black,oct(radius))
  block(r,232,chrome,chrome,oct(radius+.07),218)
 }
 // Street level. The coat check screen conceals entry from the long centre line.
 const entry=add('Velvet rope',12,14,5,7,0,rose,121,wood)
 entry.props=[[2,5,-2,2],[4,6,16]]
 block(entry,0,foam,black,[[1.2,2.9],[3.1,2.9],[3.8,3.6],[3.8,4.05],[2.9,3.6],[1.2,3.6]])
 entry.paint[5]=mat(neon,280)
 entry.lights=[[1,1,rose,160],[4,2],[2.5,5.8,gold,155]]
 const bar=add('Cherry bar',4,14,8,7,0,rose,10,wood)
 bar.paint[2]=mat(22,230)
 block(bar,112,neon,black,[[1.45,1.55],[3.9,1.55],[4.85,2.5],[4.85,5.5],[4,5.5],[4,2.95],[3.55,2.5],[1.45,2.5]])
 box(bar,.1,3.2,.65,2.8,108,wood,41)
 bar.props=[[1,5,16],[6,5,17]]
 bar.lights=[[2,2,rose,175],[2,5,gold,160],[6,3]]
 const east=add('Coat check',17,14,8,7,0,ice,118,64)
 east.paint[3]=mat(glass,260)
 block(east,117,chrome,black,[[2.6,2],[5.4,2],[5.4,2.85],[3.45,2.85],[3.45,4.8],[2.6,4.8]])
 east.props=[[6,5,14],[1,6,16]]
 const stairFoot=add('Blue landing',25,14,4,6,0,ice,118,glass)
 const back=add('Staff only',8,21,13,3,0,jade,131,31,0,2.55)
 back.paint[1]=mat(132)
 box(back,4.6,0,1.2,.95,0,29);box(back,8.2,2.15,1.25,.85,0,29)
 link(bar,entry,3,2);link(entry,east,2,1);link(east,stairFoot,3,2)
 link(bar,back,2,1,1);link(entry,back,2,0,2);link(east,back,2,1,1)
 const dance=add('The drop',12,6,5,8,0,violet,124,97,6)
 dance.paint[1]=mat(127,260)
 dance.reach=720;dance.ambient=56;dance.lights=[[1,1.25,rose,175],[4,1.25,ice,180],[1,6.75,ice,180],[4,6.75,rose,175]]
 const west=add('Bass stacks',4,6,8,8,0,rose,79,97)
 west.paint[2]=mat(foam)
 column(west,2,2.7,.9,foam);column(west,5.5,5.4,.82,foam)
 box(west,.1,5,1.7,2.9,90,wood,36)
 west.props=[[3,6,10],[6,1,16]]
 const pit=add('Ice bucket',17,6,8,8,0,ice,123,glass)
 pit.paint[3]=mat(120,275)
 block(pit,105,chrome,41,[[2.25,3.35],[3.25,2.35],[4.85,2.35],[5.85,3.35],[5.85,4.65],[4.85,5.65],[3.25,5.65],[2.25,4.65]])
 column(pit,4.05,4,.55,glass)
 pit.props=[[1,1,17],[6,6,17]]
 link(west,dance,4,1);link(dance,pit,4,3);link(dance,entry,3,1)
 link(west,bar,3,2);link(pit,east,3,4)
 const lounge=add('Green room',4,0,8,6,0,gold,119,80)
 lounge.props=[[3,1,10],[3,3,15],[6,1,17]]
 lounge.paint[4]=mat(wood)
 const foot=add('Red landing',0,0,4,6,0,rose,10,neon)
 const low=add('Box office',12,0,5,6,0,gold,41,wood)
 low.paint[3]=mat(81);low.paint[2]=mat(81)
 const booth=add('Sound booth',17,0,8,6,0,violet,79,foam)
 booth.paint[4]=mat(100,260)
 box(booth,1.85,1.45,4.75,1.1,108,97,29)
 booth.props=[[6,4,14],[3,3,33]]
 link(foot,lounge,3,1);link(lounge,west,3,4);link(lounge,low,3,2)
 link(low,booth,2,1);link(booth,pit,3,1);link(low,dance,3,1)
 const lift=add('Express',12,-4,4,4,0,gold,77,81,5);lift.side=3
 const red=add('Red stairs',0,6,4,8,0,rose,128,36,3);red.flight=2
 const blue=add('Blue runway',25,6,4,8,0,ice,28,64,4);blue.flight=1
 // Upper circle. An enclosed west route and open-air east arcade frame the glass.
 const vip=add('Velvet room',0,14,12,6,1,rose,121,wood,0,3.7)
 vip.props=[[2,4,10],[5,4,15],[10,4,17]]
 column(vip,5.5,2,.75,black)
 box(vip,7.8,3.3,1.1,2.7,0,97)
 vip.paint[5]=mat(80,260)
 const dj=add('DJ booth',12,14,5,5,1,violet,79,foam,0,3.55)
 dj.paint[5]=mat(100,250)
 block(dj,101,97,29,[[.95,1.6],[4.05,1.6],[4.05,2.6],[3.55,2.85],[1.45,2.85],[.95,2.6]])
 dj.lights=[[1,1,ice,180],[4,1,rose,180],[2.5,4.5]]
 const sky=add('Moon garden',17,14,8,6,1,jade,82,44,7,3.8)
 sky.props=[[1,4,17],[6,1,17],[6,4,16]]
 box(sky,2.8,1.85,1.65,2.35,103,112,52)
 const hall=add('Mirror gallery',8,6,4,8,1,gold,77,83,0,3.55)
 hall.paint[2]=mat(126,280)
 box(hall,0,2.5,1.3,2.25,0,wood)
 const terrace=add('Palm terrace',17,6,8,8,1,jade,82,44,7,3.8)
 terrace.props=[[1,1,17],[6,5,17],[2,6,16]]
 column(terrace,4.5,3,.92,112)
 box(terrace,.1,4.75,2.5,.87,99,112,52)
 const high=add('Spotlight',8,0,9,6,1,gold,41,wood,0,3.55)
 high.paint[4]=mat(81)
 column(high,2.9,3.2,.72,black)
 high.props=[[1,1,16]]
 const balcony=add('Blue room',17,0,8,6,1,ice,37,64,0,3.55)
 balcony.props=[[3,1,10],[5,4,16]]
 balcony.paint[4]=mat(83,270)
 block(balcony,110,glass,41,[[2.4,3],[4.6,3],[5,3.4],[4.6,3.85],[2.4,3.85]])
 const crest=add('Blue crest',25,0,4,6,1,ice,118,glass,0,3.55)
 link(vip,dj,3,1);link(dj,sky,2,3);link(hall,vip,3,0)
 link(dance,dj,3,1);link(terrace,sky,8,0)
 link(hall,dance,4,1);link(dance,terrace,4,3)
 link(high,hall,3,1);link(high,dance,3,1);link(high,balcony,3,1)
 link(balcony,terrace,3,1);link(balcony,crest,3,2)
 // Ribbed proscenium over the dance floor approaches. Keep 2.6 m clear.
 for(const [r,x,length] of [[west,6.8,4],[pit,.1,4]]){
  const z=r===west?1:3
  for(let j=0;j<3;j++){
   const beam=box(r,x+j*.4,z,.19,length,304,chrome,black,267+j*9)
   beam.paint[2]=mat(j===1?124:34,110)
  }
 }
 // A suspended canopy outlines the bar from either entrance.
 for(const [x,z,w,d] of [[1.2,1.35,3.9,1.15],[4,2.5,1.1,3.25]]){
  const canopy=box(bar,x,z,w,d,299,neon,wood,255)
  canopy.paint[2]=mat(34)
 }
 for(const x of [.08,4.25]){
  box(dj,x,.12,.67,.78,237,foam,chrome)
  box(dj,x-.01,.1,.69,.82,196,neon,chrome,174)
 }
 // The terrace's wall-height trellis breaks up its skyline.
 for(const z of [1,3.6,6.2]){
  box(terrace,6.9,z,.45,.45,292,wood)
  box(terrace,5.4,z,2.55,.45,319,82,82,292)
 }
 box(terrace,6.85,.55,.55,6.6,343,wood,wood,319)
 box(sky,.1,5.35,5.6,.57,75,82,wood)
 return {name:'Last Call',rooms,width:3,style:4,sky:3}
}
if(typeof module!=='undefined')module.exports.lastCall=lastCall

function velvet(){
 const rooms=[],rose='#ff9ebe',ice='#83daff',gold='#ffd39b',jade='#85ffe0',violet='#c1acff'
 const mat=(index,scale=180,turn=0)=>({id:index+1,scale,turn,u:0,v:0})
 const chrome=129,black=77,neon=120,wood=78,glass=126,foam=96
 function add(name,x,z,w,d,level,tint,floor,wall,kind=0,clearance=3.1){
  const r={name,x:x+36,z:z+33,w,d,h:4,kind,level,elevation:level?3.6:0,clearance,
   tint,power:132,ambient:34,reach:395,theme:0,edges:{},props:[],pillars:[],
   paint:[mat(floor,200),mat(floor===124?127:floor===79||floor===121||floor===123?96:84,220),...Array(4).fill(mat(wall,235))]}
  if(kind&&kind<=6){r.upper=3.6;r.clearance=3.55}
  rooms.push(r);return r
 }
 function link(a,b,width,offset,mode=0){
  a.edges[a.name+'/'+b.name+'/'+Math.max(a.level,b.level)]={width,offset,mode}
 }
 function block(r,cm,side,cap,points,base=0){
  const s={points,cm,base,paint:[mat(cap),mat(side,205),mat(black)]}
  ;(r.solids??=[]).push(s);return s
 }
 function box(r,x,z,w,d,h,side,cap=black,base=0){
  return block(r,h,side,cap,[[x,z],[x+w,z],[x+w,z+d],[x,z+d]],base)
 }
 function column(r,x,z,radius,side){
  const oct=t=>Array.from({length:8},(_,i)=>[x+Math.round(100*t*Math.cos(Math.PI*(i+.5)/4))/100,z+Math.round(100*t*Math.sin(Math.PI*(i+.5)/4))/100])
  block(r,0,side,black,oct(radius))
  block(r,232,chrome,chrome,oct(radius+.07),218)
 }
 const lot=add('Valet parking',0,32,17,14,0,ice,7,8,7,7)
 lot.props=[[3,3,3,1],[11,9,4,1],[2,10,19,0],[6,12,-2,2],[15,3,6]]
 lot.paint[4]=mat(48,350)
 // Painted bays, raised islands and an illuminated entry canopy.
 for(const x of [1,6.2,10.5,15.4])box(lot,x,8,.09,5.9,2,13,41)
 for(const z of [1,5.8])box(lot,.1,z,5.8,.09,2,13,41)
 block(lot,68,13,51,[[6.7,3.3],[7.5,2.5],[8.1,2.5],[8.1,6.5],[7.35,7.25],[6.7,7.25]])
 for(const x of [8.6,13.8])box(lot,x,1.9,.34,.34,300,chrome)
 box(lot,8.2,0,6.4,2.7,340,neon,black,300).paint[2]=mat(34)
 box(lot,14.8,.1,2.1,1.2,105,44,51)
 // Frontage wraps around the lot and frames a recessed pair of doors.
 block(lot,665,8,49,[[.02,.01],[9.9,.01],[9.9,.52],[7.9,.52],[7.15,1.28],[.02,1.28]])
 box(lot,13.1,.02,3.89,1.32,665,8,49)
 box(lot,9.9,.02,3.2,.52,665,8,49,310)
 box(lot,7.5,1.37,7.3,.25,474,120,29,368)
 for(const x of [1.5,4.1,6.7,15.5])box(lot,x,1.38,.72,.12,565,126,29,175)
 const lobby=add('Door charge',8,26,7,6,0,rose,119,wood)
 block(lobby,112,neon,black,[[1.5,2],[3.4,2],[4.75,3.35],[4.1,4],[2.95,2.9],[1.5,2.9]])
 lobby.props=[[1,4,16],[5,1,16]]
 lobby.paint[4]=mat(120,270)
 const coats=add('Cloakroom',15,26,6,6,0,gold,79,80)
 box(coats,1.9,2,1.1,4,0,wood)
 box(coats,3,4.6,2.95,.85,107,wood,41)
 coats.paint[5]=mat(22)
 const wc=add('Washroom',21,26,4,6,0,jade,130,15)
 wc.props=[[2,1,38],[2,4,38]]
 box(wc,1.25,2.8,2.75,.16,226,29)
 box(wc,.1,3.4,.7,2.5,91,13,41)
 link(lobby,lot,3,2,1);link(lobby,coats,2,1);link(coats,wc,2,1,1)
 const floor=add('Midnight floor',12,15,13,11,0,violet,77,96,0,5.45)
 floor.paint[1]=mat(124,260);floor.paint[3]=mat(22,270);floor.paint[4]=mat(97,250)
 floor.lights=[[2,2,rose,175,440],[6,2,ice,190,520],[10,2,gold,175],[2,8,ice,175],[6,8,rose,200],[11,8,gold,180]]
 floor.reach=610;floor.ambient=46
 // Inset octagonal dance surface, raised DJ console and angled wraparound bar.
 block(floor,7,chrome,124,[[1.9,4],[3.35,2.55],[6.55,2.55],[8,4],[8,7.25],[6.55,8.7],[3.35,8.7],[1.9,7.25]])
 block(floor,119,97,29,[[.05,.05],[5.05,.05],[5.05,1.05],[3.9,2.05],[1.1,2.05],[.05,1.1]])
 box(floor,1,.06,3.3,.15,353,100,black,145)
 for(const x of [.2,4.35])box(floor,x,.4,.65,.7,265,96,chrome,119)
 block(floor,112,120,41,[[10.2,2.45],[11.35,1.3],[12.95,1.3],[12.95,2.15],[11.75,2.15],[10.95,2.95],[10.95,6.15],[11.95,7.15],[11.35,7.75],[10.2,6.6]])
 box(floor,12.3,2.4,.65,3.8,96,wood,black)
 box(floor,10,1.2,2.95,5.9,335,120,black,300).paint[2]=mat(34)
 for(const [x,z] of [[1.25,3.7],[8.85,7.8]])column(floor,x,z,.57,chrome)
 for(const z of [3,5.25,7.5])box(floor,2,z,5.9,.25,447,120,29,426).paint[2]=mat(34,125)
 block(floor,0,97,black,[[.01,8.4],[2.55,10.99],[.01,10.99]])
 const booths=add('Sunken booths',5,16,7,10,0,rose,121,80)
 booths.props=[[1,2,10,1],[3,2,15,1],[1,7,10,1],[3,7,15,1],[5,8,16]]
 block(booths,194,wood,black,[[0,4.35],[3.6,4.35],[4.4,5.15],[4,5.55],[3.35,5],[0,5]])
 link(booths,lobby,2,1);link(floor,lobby,2,0,2);link(floor,coats,2,3);link(floor,wc,2,1,2)
 link(booths,floor,4,3)
 const foot=add('Guest list',0,20,5,6,0,rose,10,36)
 foot.props=[[1,4,17]]
 link(foot,booths,3,2)
 const stairs=add('Velvet stairs',0,11,5,9,0,rose,121,80,4);stairs.flight=2
 const pass=add('Glass catwalk',20,8,5,7,0,ice,118,126,6)
 pass.lights=[[1,1,ice,175],[4,6,rose,180]];pass.reach=640
 const kitchen=add('Hot kitchen',25,8,10,7,0,jade,123,15)
 kitchen.paint[1]=mat(132);kitchen.paint[3]=mat(81)
 box(kitchen,3,2,1.2,3.25,98,chrome,28)
 box(kitchen,6,1.8,3.95,1.15,105,81,chrome)
 box(kitchen,6,1.8,3.95,1.15,298,81,29,223)
 box(kitchen,8.25,4.75,1.7,2.2,0,28)
 kitchen.props=[[1,1,8],[6,5,12]]
 const service=add('Dish return',25,15,4,8,0,ice,131,31)
 box(service,0,2.75,1.35,1.3,0,81);box(service,2.65,5.4,1.35,2.4,110,29,chrome)
 const bottom=add('Backstage',25,23,8,5,0,violet,24,29)
 bottom.props=[[4,3,5],[6,3,6]]
 box(bottom,2,2,1,3,0,96)
 const staff=add('Staff stair',29,15,4,8,0,jade,128,31,4);staff.flight=2
 link(pass,floor,3,0);link(pass,kitchen,3,2);link(kitchen,service,2,1)
 link(floor,service,2,0,2);link(service,bottom,2,0);link(floor,bottom,2,1,1)
 link(wc,bottom,2,0,2);link(coats,lot,2,0,2)
 const shady=add('Room 9',25,1,8,7,0,rose,16,70)
 shady.paint[4]=mat(8);shady.power=115;shady.ambient=35;shady.lights=[[2,1.5,rose,170],[6,5,gold,90]]
 shady.props=[[2,2,30],[5,1,16],[5,4,35],[1,5,6]]
 box(shady,3.6,.05,.15,3.35,227,17)
 const office=add('Counting room',17,1,8,7,0,gold,79,78)
 office.props=[[3,3,9],[3,1,36],[1,1,14],[6,5,5]]
 box(office,5.45,.1,2.5,.75,174,22)
 const alley=add('Loading yard',33,0,7,8,0,ice,7,8,7,5)
 alley.props=[[4,2,19,1],[5,6,6],[2,5,5]]
 block(alley,0,23,13,[[6.99,7.99],[4.2,7.99],[6.99,5.2]])
 link(shady,kitchen,2,5,1);link(office,shady,2,3,1);link(office,pass,2,0,2)
 link(shady,alley,2,1,1);link(alley,kitchen,2,0,1)
 const top=add('Champagne landing',0,5,9,6,1,rose,41,78)
 top.props=[[3,1,17],[6,4,16]]
 block(top,0,77,chrome,[[0,0],[3.25,0],[0,3.25]])
 const vip=add('VIP lounge',9,5,11,10,1,gold,121,80,0,3.75)
 vip.paint[1]=mat(84,330);vip.paint[5]=mat(83,325)
 vip.lights=[[2,2,gold,150],[7,2,rose,165],[4,7,rose,145],[9,8,gold,160]]
 vip.props=[[2,7,10],[2,5,15],[6,8,10],[6,6,15],[9,1,17]]
 block(vip,175,78,41,[[3.6,.05],[4.4,.05],[4.4,2.4],[6,4],[5.45,4.55],[3.6,2.7]])
 column(vip,4.5,6.85,.62,77)
 block(vip,0,17,77,[[.01,7.95],[2.05,9.99],[.01,9.99]])
 const privateBar=add('Members bar',13,0,7,5,1,rose,10,78)
 box(privateBar,.2,.15,1,3,105,120,41)
 privateBar.paint[4]=mat(22)
 const cards=add('Poker den',20,0,9,8,1,gold,79,17)
 cards.props=[[4,4,12],[2,4,37,1],[6,4,37,3],[4,2,37,2],[4,6,37],[1,1,16]]
 block(cards,0,78,77,[[6.5,0],[9,0],[9,2.5]])
 const high=add('Projection room',25,8,8,7,1,ice,79,96)
 high.paint[3]=mat(100,260)
 box(high,3.15,1.75,1.25,3.15,171,29,chrome)
 high.props=[[6,1,9,1],[1,5,14]]
 link(top,vip,3,2);link(privateBar,vip,2,2);link(privateBar,cards,2,1,1)
 link(vip,cards,2,0,2);link(vip,pass,3,2);link(cards,pass,2,0,2);link(cards,high,2,1);link(pass,high,3,2)
 const green=add('Green room',13,8,7,7,0,rose,79,17)
 green.props=[[1,2,10,1],[3,2,15,1],[1,5,16],[5,5,14]]
 green.paint[5]=mat(100)
 link(green,pass,3,2);link(green,floor,2,1,2);link(office,green,2,0,1)
 // Direct the first visit from the lot to the club, then upstairs and backstage.
 const guards=(r,...points)=>points.forEach(([x,z,t])=>r.props.push([x,z,-3,t]))
 guards(lobby,[5,4,3]);guards(coats,[4,2,3]);guards(booths,[4,1,0])
 guards(floor,[2,2,0],[7,1,0],[11,5,3],[6,9,2])
 guards(foot,[3,1,0]);guards(top,[6,1,3])
 guards(vip,[1,2,3],[8,5,3]);guards(privateBar,[4,1,0]);guards(cards,[7,6,3])
 guards(high,[2,1,0],[6,5,3]);guards(bottom,[1,3,2]);guards(service,[2,3,0])
 guards(kitchen,[2,5,2],[5,1,0],[7,4,3]);guards(alley,[1,2,0])
 guards(shady,[5,2,0]);guards(office,[1,5,1]);guards(green,[4,1,0])
 for(const [r,x,z,t] of [[vip,7,2,3],[cards,1,6,1],[office,5,2,3],[shady,3,5,1]])r.props.push([x,z,-4,t])
 for(const [r,x,z] of [[lot,14,5],[alley,5,4],[top,2,3],[green,4,4]])r.props.push([x,z,-5,0])
 return {name:'Velvet Vice',authored:true,rooms,width:3,style:4,sky:3}
}
if(typeof module!=='undefined')module.exports.velvet=velvet


// Second layout. Remap the shared wall lines together so room edges still meet.
// Furniture and doorway widths keep their original physical dimensions.
function velvetTwo(){
 const p=velvet(),rs=p.rooms
 p.name='Velvet Vice II'
 const X={0:0,5:6,8:11,9:12,12:16,13:17,15:20,17:23,20:26,21:28,25:33,29:38,33:43,35:46,40:52}
 const Z={0:0,1:1,5:6,8:10,11:14,15:19,16:20,20:25,23:29,26:33,28:36,32:41,46:59}
 const round=v=>Math.round(v*100)/100
 const [lot,lobby,coats,wc,dance,booths,foot,stairs,pass,kitchen,service,back,staff,shady,office,yard,top,vip,bar,cards,projection,green]=rs
 const before=layoutForDraft()
 function layoutForDraft(){return (typeof module==='undefined'?layout:require('./layout'))(p).links}
 for(const r of rs){
  const x=r.x-36,z=r.z-33,w=X[x+r.w]-X[x],d=Z[z+r.d]-Z[z],sx=w/r.w,sz=d/r.d
  if(!w||!d)throw Error('Missing wall line for '+r.name)
  for(const s of r.solids||[])s.points=s.points.map(([a,b])=>[round(a*sx),round(b*sz)])
  for(const q of r.props){q[0]=Math.floor((q[0]+.5)*sx);q[1]=Math.floor((q[1]+.5)*sz)}
  for(const q of r.lights||[]){q[0]=round(q[0]*sx);q[1]=round(q[1]*sz)}
  Object.assign(r,{x:30+X[x],z:26+Z[z],w,d,edges:{}})
 }
 stairs.x+=2;stairs.w=3
 staff.x+=1;staff.w=3
 function link(a,b,width,offset,mode=0,f=Math.max(a.level,b.level)){
  a.edges[a.name+'/'+b.name+'/'+f]={width,offset,mode}
 }
 for(const e of before){
  const a=rs[e.i],b=rs[e.j],k=e.vertical?'z':'x',dim=e.vertical?'d':'w'
  const len=Math.min(a[k]+a[dim],b[k]+b[dim])-Math.max(a[k],b[k])
  const width=Math.min(len,e.r-e.l)
  link(a,b,width,Math.round((len-width)*(e.offset/Math.max(1,e.len-e.r+e.l))),e.mode,e.f)
 }
 const paint=(id,scale=180)=>({id:id+1,scale,turn:0,u:0,v:0})
 function box(r,x,z,w,d,cm,side,cap=77,base=0){
  const u=round(x+w),v=round(z+d)
  const solid={points:[[x,z],[u,z],[u,v],[x,v]],base,cm,paint:[paint(cap),paint(side),paint(29)]}
  ;(r.solids??=[]).push(solid)
  return solid
 }
 // Align the entrance canopy with the new lobby. Leave a second tall opening
 // for the gallery and the walk-out deck on the west side of the facade.
 lot.props[3][0]=11
 lot.props[0].splice(0,2,3,6)
 yard.props[1][0]=5
 lot.clearance=8
 lot.solids=lot.solids.slice(0,7)
 link(lobby,lot,4,2,1)
 box(lot,.02,.02,7.88,1,728,8)
 box(lot,11.1,.02,1.8,1,728,8)
 box(lot,17.1,.02,5.88,1,728,8)
 box(lot,12.9,.02,4.2,.85,728,8,49,311)
 box(lot,12.15,0,5.7,3.4,348,120,77,306).paint[2]=paint(34)
 for(const x of [12.45,17.25])box(lot,x,2.55,.3,.3,306,129)
 for(const x of [1.2,3.6,5.9,18.6,21])box(lot,x,1.03,.84,.13,622,126,29,163)
 box(lot,12.1,1.1,5.9,.22,483,120,29,372)
 // West deck, 3.6 m up. A continuous slab carries the walkable collision.
 box(lot,4,0,7.75,4.5,360,120,82,328)
 for(const x of [4.12,11.28])box(lot,x,4,.32,.32,328,129)
 box(lot,4,1,.16,3.5,452,129,77,360)
 box(lot,11.59,1,.16,3.5,452,129,77,360)
 box(lot,4,4.34,7.75,.16,452,129,77,360)
 const gallery={name:'VIP promenade',x:36,z:45,w:10,d:14,h:4,level:1,elevation:3.6,clearance:3.55,kind:0,tint:'#ffb987',power:130,reach:440,ambient:39,theme:0,edges:{},paint:[paint(10),paint(84),paint(78),paint(83),paint(80),paint(78)],props:[[2,3,10,1],[4,3,15,1],[8,10,17],[1,11,16]],pillars:[]}
 box(gallery,0,6.3,4.25,1,0,78)
 box(gallery,6.2,7.8,3.8,1,125,120,41)
 const porch={walkout:true,name:'Balcony threshold',x:34,z:59,w:7,d:8,h:4,level:0,elevation:0,upper:3.6,clearance:3.55,kind:6,tint:'#ffb987',power:135,reach:600,ambient:42,theme:0,edges:{},paint:[paint(41),paint(84),paint(78),paint(78),paint(80),paint(8)],props:[],pillars:[]}
 rs.push(gallery,porch)
 vip.solids.pop() // Open the chamfered corner onto the promenade.
 link(vip,gallery,3,0)
 link(booths,porch,3,2);link(gallery,porch,3,2);link(porch,lot,3,4,0,0)
 link(foot,porch,2,0,2);link(porch,lobby,2,0,2)
 return p
}
if(typeof module!=='undefined')module.exports.velvetTwo=velvetTwo

// Long club axis runs north from valet. Reuse the fitted rooms and materials.
function velvetThree(){
 const p=velvetTwo(),rs=p.rooms
 p.name='Velvet Vice III'
 const [lot,lobby,coats,wc,hall,booths,foot,stairs,pass,kitchen,dish,back,staff,shady,office,yard,top,vip,bar,cards,projection,green,gallery,porch]=rs
 function place(r,x,z,w=r.w,d=r.d){
  Object.assign(r,{x,z,w,d,edges:{}})
  return r
 }
 function extra(src,name,x,z,w,d){
  const r=place({...src,name,props:[],solids:[],lights:[]},x,z,w,d)
  rs.push(r);return r
 }
 place(lot,37,90);place(lobby,48,82);place(coats,57,82);place(wc,65,82)
 place(porch,41,82);place(booths,43,68,10,14);place(gallery,42,68,11,14)
 place(foot,37,74);place(stairs,38,63);place(top,32,55)
 place(vip,25,42);place(bar,35,36);place(pass,44,29)
 place(cards,51,28);place(projection,63,29)
 place(green,51,29);place(back,60,29,10,9)
 place(kitchen,51,20);place(dish,46,19);place(shady,51,11);place(office,41,10);place(yard,64,19)
 place(staff,72,52)
 const west=extra(porch,'Velvet circle',39,42,5,13),east=extra(porch,'Sound desk',70,38,6,11)
 const bridge=extra(gallery,'Front gallery',41,63,3,5)
 const landing=extra(projection,'Crew landing',70,49,6,3)
 const store=extra(back,'Bottle store',70,62,10,7)
 const foyer=extra(booths,'Listening room',53,68,17,14)
 place(hall,44,38,26,30)
 Object.assign(hall,{clearance:8.6,balconies:true,solids:[],ambient:53,reach:820,
  props:[[6,6,-3,0],[18,4,-3,0],[23,15,-3,3],[10,24,-3,2],[3,20,-3,1],[20,26,-3,2]],
  lights:[[5,8,'#ff608f',200,780],[13,4,'#77edff',200,750],[21,7,'#53eaff',200,750],[12,15,'#d7a1ff',200,850],[6,23,'#66ddff',200,830],[21,23,'#ff709b',200,800]]})
 const paint=(id,scale=180)=>({id:id+1,scale,turn:0,u:0,v:0})
 const round=n=>Math.round(n*100)/100
 function poly(points,cm,side,cap=77,base=0,under=34,r=hall){
  r.solids.push({points:points.map(a=>a.map(round)),base,cm,paint:[paint(cap),paint(side),paint(under)]})
 }
 function box(x,z,w,d,...args){poly([[x,z],[x+w,z],[x+w,z+d],[x,z+d]],...args)}
 function oct(x,z,w,d,c){return [[x+c,z],[x+w-c,z],[x+w,z+c],[x+w,z+d-c],[x+w-c,z+d],[x+c,z+d],[x,z+d-c],[x,z+c]]}
 // Twin cantilevered decks with angled noses and tapered return rails.
 for(const [right,z,len] of [[false,4,13],[true,1,10]]){
  const flip=a=>right?a.map(([x,y])=>[26-x,y]).reverse():a
  poly(flip([[0,z],[3,z],[4.5,z+1.5],[4.5,z+len-1.5],[3,z+len],[0,z+len]]),360,120,82,329)
  for(const a of [[[0,z],[3,z],[3,z+.16],[0,z+.16]],[[3,z],[4.5,z+1.5],[4.32,z+1.58],[2.9,z+.16]],[[4.32,z+1.5],[4.5,z+1.5],[4.5,z+len-1.5],[4.32,z+len-1.5]],[[4.5,z+len-1.5],[3,z+len],[2.9,z+len-.16],[4.32,z+len-1.58]],[[0,z+len-.16],[3,z+len-.16],[3,z+len],[0,z+len]]])poly(flip(a),451,129,77,360)
  for(const y of [z+1.9,z+len-1.9])poly(oct(right?22.4:2.4,y-.6,1.2,1.2,.32),329,97)
 }
 hall.paint[3]=paint(96,265)
 // Tiered light strips run up behind the DJ and around the centre truss.
 for(const x of [6.6,18.2]){
  box(x,.1,1.2,1.5,565,97)
  for(let n=0;n<4;n++)box(x-.08,.05,1.36,1.65,145+n*120,126,77,120+n*120)
 }
 for(const x of [16,21])box(x,28.4,3,1.5,117,120,41)
 const crown=oct(9,11,8,8,2.25),rim=oct(9.48,11.48,7.04,7.04,1.98)
 for(let i=0;i<8;i++){
  const j=(i+1)%8
  poly([crown[i],crown[j],rim[j],rim[i]],518,126,77,476,34)
  if(!(i%2))box(crown[i][0],crown[i][1],.12,.12,0,129,77,518)
 }
 // Illuminated octagonal dance surface, overhead rig and DJ rostrum.
 poly(oct(5.5,7.5,15,15,4),7,129,124)
 poly(oct(6,8,14,14,3.7),12,120,34,7)
 const outer=oct(6,8,14,14,3.7),inner=oct(6.5,8.5,13,13,3.4)
 for(let i=0;i<8;i++){
  const j=(i+1)%8
  poly([outer[i],outer[j],inner[j],inner[i]],635,120,77,604,i%2?126:34)
  if(i%2)box(outer[i][0],outer[i][1],.2,.2,0,129,77,635)
 }
 poly(oct(8,.08,10,3.8,1),115,97,29)
 for(const x of [8.6,16])box(x,.6,1.4,1.4,360,129,77,115)
 for(let i=0;i<11;i++)box(9.8+i*.6,.1,.42,.2,350+[60,130,10,210,85,170][i%6],i%2?126:34,77,127)
 // Main bar and split entry screens.
 poly([[25.95,18],[25.95,19.3],[22.6,19.3],[21,21],[21,25],[19.7,25],[19.7,20.5],[22,18]],112,120,41)
 box(25,20,1,6,214,78)
 box(19.5,18,6.5,7.3,340,120,77,310)
 for(const [x,z] of [[5,24],[15,25]]){
  poly(oct(x,z,1.6,1.6,.45),0,129)
  poly(oct(x-.1,z-.1,1.8,1.8,.5),280,126,77,256)
 }
 poly([[0,25],[5,30],[0,30]],0,78)
 foyer.props=[[3,4,10,1],[6,4,15,1],[14,9,10,3],[11,9,15,1],[8,8,-3,2],[13,3,17]]
 poly([[0,7],[6,7],[8,9],[7,10],[5.5,8.5],[0,8.5]],0,78,77,0,34,foyer)
 box(10,4,7,1,165,120,41,0,34,foyer)
 store.props=[[2,3,5],[5,4,6],[8,4,5],[6,2,-3,3]]
 // Explicit circulation. Close incidental shared walls.
 const layoutFn=typeof module==='undefined'?layout:require('./layout')
 const links=layoutFn(p).links
 for(const d of links)rs[d.i].edges[d.key]={mode:2}
 function open(a,b,width=3,offset,mode=0,f){
  const d=links.find(d=>(f===undefined||d.f===f)&&((rs[d.i]===a&&rs[d.j]===b)||(rs[d.i]===b&&rs[d.j]===a)))
  if(!d)throw Error(a.name+' / '+b.name)
  rs[d.i].edges[d.key]={mode,width,...(offset==null?{}:{offset})}
 }
 open(lobby,lot,4,2,1);open(porch,lot,3,4);open(gallery,porch,3,3);open(booths,porch,3,2)
 open(lobby,coats,2,2);open(coats,wc,2,2);open(coats,foyer,3,1);open(lobby,booths,3,0)
 open(booths,foot,3,2);open(foot,stairs);open(stairs,top);open(top,bridge);open(bridge,gallery,2)
 open(booths,hall,3,5);open(foyer,hall,5,1);open(foyer,booths,2,10)
 open(top,vip,2,5);open(vip,west,5,3);open(west,hall,6,3);open(vip,bar,3,0)
 open(bar,pass,2,0);open(pass,cards,3);open(cards,projection,3,4);open(projection,east,3)
 open(east,hall,5,3);open(east,landing);open(landing,staff);open(staff,store);open(store,hall,3,1)
 open(hall,pass,3,1);open(pass,green);open(green,back,3,3);open(back,hall,3,4)
 open(green,kitchen,3,3,1);open(kitchen,dish,2,3);open(dish,pass,2,1);open(dish,office,2,1,1)
 open(kitchen,shady,3,4);open(office,shady,2,1,1);open(kitchen,yard,2,4);open(back,yard,2,2,1)
 return p
}
if(typeof module!=='undefined')module.exports.velvetThree=velvetThree

// Nightline. Independent floor plan, measured in metres from the NW corner.
function nightline(){
 const rooms=[],p={name:'Nightline',authored:true,width:3,style:4,sky:3,rooms}
 const mat=(n,scale=180)=>({id:n+1,scale,turn:0,u:0,v:0})
 const brass=129,onyx=77,oak=78,light=34,red=120,ice=126
 const amber='#ffbb79',blue='#76d9ff',rose='#ff789d',mint='#80ffd6'
 function room(name,x,z,w,d,tint,floor=82,wall=78,level=0,kind=0,clearance=3.25){
  const r={name,x,z,w,d,h:4,tint,level,kind,elevation:level*3.6,clearance,
   power:144,reach:560,ambient:42,theme:0,props:[],pillars:[],edges:{},solids:[],
   paint:[mat(floor,220),mat(84,240),...Array.from({length:4},()=>mat(wall,260))]}
  if(kind===6||kind===2||kind===4)Object.assign(r,{upper:3.6,clearance:3.8})
  if(kind===6)r.walkout=true
  rooms.push(r);return r
 }
 const up=(name,x,z,w,d,tint,floor=82,wall=78)=>room(name,x,z,w,d,tint,floor,wall,1,0,3.8)
 const deck=(name,x,z,w,d,tint)=>room(name,x,z,w,d,tint,41,97,0,6)
 const round=n=>Math.round(n*100)/100
 function poly(r,points,cm,side,cap=onyx,base=0,under=light){
  r.solids.push({points:points.map(v=>v.map(round)),base,cm,paint:[mat(cap),mat(side),mat(under)]})
 }
 const box=(r,x,z,w,d,...a)=>poly(r,[[x,z],[x+w,z],[x+w,z+d],[x,z+d]],...a)
 const cut=(r,x,z,w,d,c,...a)=>poly(r,[[x+c,z],[x+w-c,z],[x+w,z+c],[x+w,z+d-c],[x+w-c,z+d],[x+c,z+d],[x,z+d-c],[x,z+c]],...a)
 function pier(r,x,z,h=0){
  cut(r,x-.65,z-.65,1.3,1.3,.32,h,97)
  cut(r,x-.74,z-.74,1.48,1.48,.36,254,ice,brass,222)
 }
 function booth(r,x,z){
  r.props.push([x,z,10],[x,z+2,15])
  box(r,x-1.4,z-.53,3.8,.24,138,red,oak)
 }
 // Motor court. Offset the club entrance from the drop-off and the start.
 const lot=room('Night drop',43,92,32,18,blue,77,8,0,7,9)
 lot.props=[[5,10,3,1],[16,13,4,1],[26,10,3,3],[9,15,-2,2],[29,5,-3,3],[2,4,-5,0]]
 for(const x of [1,9,12,20,22,30])box(lot,x,8,.1,8,3,41,41)
 for(const x of [10,21])cut(lot,x,7,1.4,7,.55,84,97,29)
 for(const [x,w] of [[0,5.92],[10.08,10.86],[25.06,6.94]])box(lot,x,.02,w,.66,770,8)
 box(lot,20.94,.02,4.12,.66,770,8,77,326)
 poly(lot,[[17,0],[29,0],[29,2],[26,5],[20,5],[17,2]],374,red,77,335)
 for(const x of [19.8,25.9])box(lot,x,3.8,.32,.32,335,brass)
 for(let j=0;j<3;j++)box(lot,17+j,.7,12-j*2,.32,457+62*j,ice,77,432+62*j)
 for(const x of [1,3,12,14,16,29,31])box(lot,x,.7,.38,.2,682,light,77,100)
 const ticket=room('Box office',57,83,14,9,amber)
 ticket.props=[[2,6,16],[11,2,17],[6,3,-3,3]]
 poly(ticket,[[4,0],[5.2,0],[5.2,3],[8,5],[7,6],[4,4]],0,97)
 poly(ticket,[[11,4],[14,2],[14,3.5],[12,5],[12,7],[11,7]],112,red,41)
 const wash=room('Powder room',71,83,7,9,mint,41,29)
 wash.props=[[5,2,38],[5,6,38]]
 box(wash,3,4.3,4,.25,222,78);box(wash,.2,5,1,3,94,29,41)
 const cloak=deck('Coat gallery',45,83,12,9,amber)
 const lobby=room('Departures',52,73,14,10,rose,82,96)
 lobby.props=[[2,6,17],[11,6,-3,3],[7,2,-3,0]]
 poly(lobby,[[5,4],[7,4],[10,7],[9,8],[5,6]],0,78)
 box(lobby,11,0,3,2,124,120,41)
 const foot=room('Usher station',45,73,7,10,amber)
 foot.props=[[1,2,16],[4,6,-3,1]]
 const stair=room('Grand stair',35,77,10,3,rose,82,97,0,2)
 const top=up('Clock landing',28,70,7,13,amber)
 top.props=[[1,10,17],[3,4,-3,0]]
 const aisle=up('Dress circle',35,70,17,7,amber)
 const southRoom=up('Orchestra lounge',52,73,14,4,rose)
 const terrace=up('Cloak bar',45,77,12,6,amber)
 box(terrace,0,1.4,4.5,1,112,78,41);terrace.props=[[10,3,16],[6,3,-3,3]]
 booth(aisle,4,2);box(aisle,9,3,1,4,168,97);aisle.props.push([12,2,-3,3])
 southRoom.props=[[11,2,16],[7,2,-3,3]]
 const south=deck('Front boxes',52,70,14,3,rose)
 const hall=room('Terminus',39,36,30,34,'#d7b6ff',77,96,0,0,10.4)
 hall.balconies=true;hall.paint[1]=mat(124,360);hall.reach=940;hall.ambient=52
 hall.lights=[[4,8,blue,200,880],[14,7,rose,200,950],[24,7,amber,195,820],[6,18,rose,200,870],[16,17,blue,200,900],[25,17,rose,200,950],[9,27,amber,185,840],[23,28,blue,200,890]]
 hall.props=[[5,4,-3,0],[10,5,-3,0],[18,27,-3,2],[27,24,-3,1],[11,28,-3,1],[5,18,-3,3],[25,6,-3,3],[23,13,-5,1]]
 // Three inset thresholds open to projecting decks. Coordinates along each facade.
 function balcony(r,point,len,depth){
  const shape=(a,...args)=>poly(r,a.map(([u,v])=>point(u,v)),...args)
  const lip=depth-1.5
  shape([[0,0],[len,0],[len,lip],[len-1.5,depth],[1.5,depth],[0,lip]],360,red,82,326)
  const rail=[[0,0],[0,lip],[1.5,depth],[len-1.5,depth],[len,lip],[len,0]]
  const inset=[[.18,0],[.18,lip-.08],[1.58,depth-.18],[len-1.58,depth-.18],[len-.18,lip-.08],[len-.18,0]]
  for(let i=0;i<5;i++)shape([rail[i],rail[i+1],inset[i+1],inset[i]],449,brass,41,360)
  for(const at of [2,len-2])pier(r,...point(at,depth-1.5),326)
 }
 balcony(lot,(u,v)=>[2+u,v],12,4.8)
 balcony(hall,(u,v)=>[13+u,34-v],14,5)
 balcony(hall,(u,v)=>[v,7+u],16,4.4)
 balcony(hall,(u,v)=>[6+u,v],17,4.6)
 // Inlaid dance apron and a pair of converging runway stripes.
 cut(hall,6,6,17,21,4,6,brass,126)
 cut(hall,6.45,6.45,16.1,20.1,3.8,12,red,124,6)
 for(const z of [11,21]){
  poly(hall,[[8,z],[16,z],[19,z+1.2],[16,z+.55],[8,z+.55]],15,41,34,12)
 }
 // Art deco fan behind the DJ, flanked by stepped speaker stacks.
 poly(hall,[[30,9],[30,23],[27,23],[24,20],[24,12],[27,9]],104,97,82)
 poly(hall,[[27,12],[27,20],[26,20],[25,19],[25,13],[26,12]],218,120,41,104)
 for(let i=-6;i<=6;i++){
  const z=16+i*.86,h=895-Math.abs(i)*83
  box(hall,29.4,z-.32,.54,.64,h,i%2?brass:ice,77,104)
  box(hall,29.2,z-.32,.21,.64,h,light,41,h-58)
 }
 for(const z of [9.6,20.7]){
  box(hall,27.4,z,1.6,1.6,485,96,77,104)
  for(let i=0;i<3;i++)box(hall,27.25,z-.07,1.8,1.74,214+90*i,ice,77,194+90*i)
 }
 // Suspended fins step down toward the console, framing the room across its width.
 for(let i=0;i<7;i++){
  const x=6.8+i*2.65,y=780-i*37,a=Math.abs(i-3)
  poly(hall,[[x,7+a],[x+.8,8+a],[x+.8,24-a],[x,25-a]],y+42,i%2?red:ice,77,y,i%2?34:126)
  for(const z of [9+a,23-a])box(hall,x+.25,z,.16,.16,0,brass,77,y+42)
 }
 // Crescent bar on the southwest flank with a short path behind it.
 poly(hall,[[.1,25],[4,25],[8,28],[8,32],[6.8,32],[6.8,28.8],[3.6,26.2],[.1,26.2]],115,120,41)
 box(hall,.1,28,1,5,245,78);box(hall,.1,27.9,1.2,5.2,269,126,77,245)
 for(const [x,z] of [[3,3],[26,26],[11,30],[24,5]])pier(hall,x,z)
 poly(hall,[[0,0],[2.6,0],[0,2.6]],0,97)
 poly(hall,[[30,34],[25,34],[30,29]],0,97)
 // Recessed seating bays under the side decks and angled acoustic baffles.
 hall.props.push([10,1,10],[10,3,15],[19,32,10],[19,30,15],[2,16,10,1],[4,16,15,1])
 for(const x of [6,9,20,24]){
  box(hall,x,.03,.44,.22,856,brass,77,475)
  if(x!==20)box(hall,x,33.75,.44,.22,856,brass,77,475)
 }
 poly(hall,[[30,0],[30,4],[26,0]],0,97)
 poly(hall,[[.02,5],[.02,2.7],[4.7,6],[3,6]],185,78,41)
 poly(hall,[[20,25],[21,24],[24,27],[23,28]],134,78,41)
 const west=deck('Royal boxes',34,43,5,16,amber)
 const vip=up('First class',20,43,14,16,amber,10,78)
 booth(vip,3,3);booth(vip,9,11)
 poly(vip,[[4,7],[7,7],[10,4],[11,5],[8,8],[4,8]],148,120,41)
 vip.props.push([2,12,17],[12,3,16],[6,5,-3,2],[3,10,-4,1],[11,8,-3,3])
 const smoke=up('Cigar salon',28,59,11,11,rose)
 booth(smoke,7,5);smoke.props.push([2,4,-3,0],[8,1,17])
 poly(smoke,[[0,7],[4,11],[0,11]],0,78)
 const bar=up('Sleeper bar',24,30,15,13,rose,10,97)
 poly(bar,[[0,4],[6,4],[9,7],[9,11],[7.7,11],[7.7,7.6],[5.4,5.3],[0,5.3]],117,78,41)
 box(bar,0,7,1,5,244,97);bar.props=[[12,7,-3,3],[6,2,16],[3,8,-3,1]]
 const cards=up('High stakes',30,20,15,10,amber)
 cards.props=[[7,4,12],[5,4,37,1],[9,4,37,3],[7,2,37,2],[7,6,37],[2,2,17],[11,6,-4,3],[3,5,-3,0]]
 box(cards,11,0,1,4,185,78)
 const boothRoom=up('Lighting control',45,20,17,10,blue,41,96)
 boothRoom.props=[[3,6,9],[3,4,36],[13,2,14],[10,7,-3,3],[5,1,-3,0]]
 box(boothRoom,7,0,1,6,221,97);box(boothRoom,12,8,5,1,110,97,41)
 const north=deck('Light bridge',45,30,17,6,blue)
 const crew=up('Crew lockers',62,20,14,9,mint,41,97)
 box(crew,4,4,5,1,220,97);crew.props=[[12,1,14],[2,6,-3,1],[9,2,6]]
 const service=room('Rigging stair',70,29,3,11,blue,41,97,0,4)
 const wing=room('Stage right',69,40,10,11,blue,41,97)
 wing.props=[[7,2,5],[7,5,6],[2,8,-3,0]]
 poly(wing,[[4,4],[6,6],[6,11],[5,11],[5,6.5],[3,4.5]],0,97)
 const pit=room('Record shop',69,51,11,15,rose,82,78)
 pit.props=[[8,3,14],[1,11,16],[6,8,-3,3],[9,12,-5,1]]
 for(const [x,z] of [[0,6],[6,10],[6,4]])box(pit,x,z,5,1,161,78,41)
 const green=room('Green room',39,27,6,9,amber)
 green.props=[[1,3,10,1],[4,4,-3,1],[1,6,16]]
 const kitchen=room('Galley',45,20,17,10,mint,41,29)
 kitchen.props=[[1,2,8],[7,2,-3,0],[13,7,-3,1],[4,8,6]]
 box(kitchen,4,3,6,1.5,102,97,41);box(kitchen,10,6,1.4,4,112,29,41)
 box(kitchen,4,3,6,1.5,295,77,41,238);box(kitchen,15.6,0,1.4,4,202,29)
 const freight=room('Receiving',62,20,14,9,blue,41,97)
 freight.props=[[2,6,6],[11,3,5],[9,7,5],[3,2,-3,1]]
 box(freight,6,2,1,7,0,97)
 const yard=room('Freight court',62,7,14,13,blue,77,8,0,7,6)
 yard.props=[[10,4,19,1],[3,2,5],[5,9,-3,2],[11,10,-5,2]]
 cut(yard,4,4,4,3,.6,182,97)
 const den=room('Room thirteen',48,9,14,11,rose,10,78)
 den.props=[[3,3,30],[1,1,16],[5,8,35],[11,8,6],[9,2,-3,0],[3,6,-4,1]]
 poly(den,[[6,0],[7,0],[7,4],[10,6],[9,7],[6,5]],0,78)
 const office=room('Dispatch safe',34,9,14,11,amber,82,97)
 office.props=[[4,4,9],[4,2,36],[1,2,14],[11,7,5],[9,3,-3,1],[3,8,-4,2]]
 box(office,7,5,1,6,199,78)
 const pantry=room('Dry stores',34,20,11,7,mint,41,29)
 pantry.props=[[1,2,6],[5,4,-3,3],[3,5,5]]
 box(pantry,6,0,1,4,221,97)
 // Open only intentional connections, including the two distinct glass levels.
 const links=(typeof module==='undefined'?layout:require('./layout'))(p).links
 for(const e of links)rooms[e.i].edges[e.key]={mode:2}
 function join(a,b,width,offset,mode=0){
  const e=links.find(e=>rooms[e.i]===a&&rooms[e.j]===b||rooms[e.j]===a&&rooms[e.i]===b)
  if(!e)throw Error(a.name+' to '+b.name)
  rooms[e.i].edges[e.key]={width,offset,mode}
 }
 join(lot,ticket,4,7,1);join(lot,cloak,4,3);join(ticket,wash,2,0);join(ticket,lobby,3,0)
 join(cloak,ticket,2,2,1);join(cloak,foot,3,2);join(foot,lobby,3,3);join(lobby,south,4,8)
 join(foot,stair,3,0);join(stair,top,3,0);join(top,aisle,3,2);join(aisle,southRoom,3,0)
 join(aisle,terrace,3,3);join(terrace,cloak,4,3);join(southRoom,south,5,3);join(south,hall,6,4)
 join(top,smoke,3,4);join(smoke,vip,3,1);join(vip,west,6,5);join(west,hall,7,4)
 join(vip,bar,3,2);join(bar,cards,3,4);join(cards,boothRoom,3,4);join(boothRoom,north,6,5)
 join(boothRoom,crew,3,3);join(crew,service,3,0);join(service,wing,3,0)
 join(wing,hall,3,1);join(wing,pit,3,1);join(pit,hall,4,8);join(hall,north,7,5)
 join(hall,green,2,3);join(green,pantry,2,2);join(north,kitchen,4,4,1)
 join(kitchen,pantry,2,4);join(kitchen,freight,3,5);join(freight,yard,3,9,1)
 join(yard,den,3,5);join(kitchen,den,3,4,1);join(den,office,3,5,1);join(office,pantry,3,2)
 return p
}
if(typeof module!=='undefined')module.exports.nightline=nightline

// Blowdown: five chambers with interleaved circulation above and below the main.
function blowdown(){
 const rooms=[],p={name:'Blowdown',style:1,width:3,sky:2,authored:true,rooms}
 const cold='#85deff',hot='#ffa568',mint='#89ffcc',gold='#ffe2a0'
 const mat=(id,scale=165)=>({id:id+1,scale,turn:0,u:0,v:0})
 function add(name,x,z,w,d,tint,level=0,kind=0,theme=0){
  const r={name,x,z,w,d,level,kind,h:4,theme,tint,elevation:4*level,clearance:3.55,
   power:138,ambient:43,reach:560,props:[],solids:[],edges:{},pillars:[],type:kind?1:2}
  if(kind){r.upper=4;if(kind===6)r.walkout=true}
  rooms.push(r);return r
 }
 const round=v=>Math.round(v*100)/100
 function solid(r,points,cm,side=97,cap=77,base=0,under=129){
  const s={points:points.map(a=>a.map(round)),cm,base,paint:[mat(cap),mat(side),mat(under)]}
  r.solids.push(s);return s
 }
 function box(r,x,z,w,d,...args){return solid(r,[[x,z],[x+w,z],[x+w,z+d],[x,z+d]],...args)}
 function drum(r,x,z,radius,band=120,top=0){
  const ring=(t,...args)=>solid(r,Array.from({length:12},(_,i)=>[x+t*Math.cos(i*Math.PI/6),z+t*Math.sin(i*Math.PI/6)]),...args)
  ring(radius,top,129,97)
  ring(radius+.11,28,97,77)
  ring(radius+.09,top?top-8:247,band,129,top?top-28:217)
 }
 function run(r,x,z,w,d,y){
  box(r,x,z,w,d,y+34,129,77,y,97)
  const across=w>d
  for(let i=1;i<(across?w:d);i+=3)
   box(r,x+(across?i:-.06),z+(across?-.06:i),across?.18:w+.12,across?d+.12:.18,y+39,97,77,y-6,97)
 }
 const intake=add('Intake',30,47,14,14,cold)
 const pump=add('Surge well',48,47,16,16,mint,0,0,3)
 const heat=add('Boiler bank',68,49,14,14,hot,0,0,2)
 const filter=add('Scrubbers',30,47,14,14,gold,1,0,4)
 const desk=add('Switchgear',68,49,14,14,cold,1,0,1)
 const west=add('West inspection grate',44,51,4,8,cold,0,6)
 const east=add('East inspection grate',64,51,4,8,hot,0,6)
 // First bend protects the start. A waist-high spillway curls around the standpipe.
 intake.props=[[2,11,-2,2],[2,2,-3,0],[10,5,-3,3],[7,11,-3,2],[12,2,6],[4,10,5],[1,5,-5,1]]
 solid(intake,[[0,7],[3,7],[5,9],[4,10],[2.5,8.5],[0,8.5]],0)
 drum(intake,6.5,5.4,1.55,126)
 solid(intake,[[6,7.7],[8,7.7],[10,9.7],[10,11],[9,11],[9,10.2],[7.6,8.8],[6,8.8]],113,29,41)
 solid(intake,[[10.6,0],[14,0],[14,3.4]],0,29)
 run(intake,2,0,.6,14,289)
 intake.lights=[[3,11,cold,170],[8,3,mint,175],[12,9,cold,180]]
 // The live main is the fast, exposed crossing. Its two housings shelter the ends.
 Object.assign(pump,{clearance:8.1,balconies:true,reach:770,
  lights:[[3,4,cold,195],[12,3,mint,185],[5,12,gold,200],[12,13,hot,195]],
  props:[[2,2,-3,0],[9,4,-3,0],[14,13,-3,3],[6,13,-3,2],[11,10,-4,3],[3,10,-5,0]]})
 box(pump,0,6.92,16,2.16,400,129,41,365)
 box(pump,0,6.74,16,2.52,365,97,129,306)
 box(pump,0,7.1,16,1.8,306,129,97,275)
 for(const x of [1.6,5.8,10,14.2])box(pump,x,6.64,.24,2.72,403,120,97,266)
 for(const [x,z] of [[0,5.4],[13.2,6.6]])box(pump,x,z,2.8,4,400,97,41,358)
 box(pump,0,5.4,2.6,.5,524,97,129,400)
 box(pump,13.4,10.1,2.6,.5,524,97,129,400)
 box(pump,6.8,9.08,2.4,1.92,400,97,41).ladder=3
 // Shield the ladder landing without narrowing the main walking surface.
 box(pump,6.85,9.1,.4,1.55,525,29,97,400)
 box(pump,8.7,9.1,.4,1.55,525,29,97,400)
 for(const [x,z] of [[4.1,6.4],[10.5,9.1]]){
  box(pump,x,z,1.6,.48,508,29,97,400)
  box(pump,x,z,1.6,.48,400,129,97,333)
 }
 for(const z of [1,14.55])for(const x of [2,8.5,14]){
  box(pump,x,z,.42,.38,0,97)
  box(pump,x-.04,z-.04,.5,.46,589,126,77,540)
 }
 drum(pump,4.3,5.2,1.32,126);drum(pump,11.9,2.2,1.18,120)
 drum(pump,12.4,12.3,1.14,126,152)
 solid(pump,[[1,11.5],[3,11.5],[5,13.5],[4.2,14.3],[2.6,12.7],[1,12.7]],116,29,41)
 solid(pump,[[7,0],[8.2,0],[8.2,2.8],[6.6,4.4],[5.8,3.6],[7,2.4]],0)
 run(pump,0,2,16,.7,680);run(pump,0,13,16,.7,680)
 // Two different levels of heat exchangers leave a winding figure eight.
 heat.props=[[2,10,-3,1],[6,2,-3,0],[10,8,-3,3],[11,3,-4,3],[3,1,6],[12,11,5]]
 drum(heat,4.2,5,1.72);drum(heat,9.1,10.4,1.56,120,174)
 solid(heat,[[7.2,4],[11,4],[11,5],[8.2,5],[8.2,7.5],[7.2,7.5]],125,97,29)
 solid(heat,[[0,12],[2,14],[0,14]],0,29)
 box(heat,12,5.5,2,1.2,0)
 run(heat,4,0,.52,14,292);run(heat,9,0,.52,14,292)
 heat.lights=[[3,3,hot,194],[11,7,gold,175],[5,12,hot,185]]
 // Opposing wedge-shaped filter beds, with a path around the backs.
 filter.props=[[2,4,-3,0],[11,10,-3,3],[4,11,-4,1],[7,2,-3,0],[1,9,6],[12,2,-5,0]]
 solid(filter,[[2,6],[5,3],[6,4],[3,7]],0)
 solid(filter,[[3,8],[5,8],[8,11],[7,12]],119,29,41)
 solid(filter,[[8,4],[9,3],[12,6],[11,7]],135,97,41)
 drum(filter,8.3,7.6,1.05,126)
 box(filter,0,12,2,2,0)
 run(filter,0,9.2,14,.55,286)
 filter.lights=[[3,3,gold,180],[4,10,hot,170],[12,8,gold,174]]
 // A split control island and two full-height cabinets with a blind return.
 desk.props=[[3,2,-3,0],[11,4,-3,3],[5,11,-3,2],[10,10,-4,3],[12,2,14],[10,6,36],[9,6,9,1]]
 solid(desk,[[3,4],[4,3],[7,6],[7,9],[5.8,9],[5.8,6.6]],121,97,41)
 box(desk,8,0,1.25,4.2,0)
 box(desk,8,8.3,4,1.2,0,29)
 solid(desk,[[0,10],[2.8,10],[4,11.2],[3,12.2],[2.1,11.3],[0,11.3]],135)
 run(desk,1,0,.45,14,286)
 desk.lights=[[3,6,cold,180],[11,2,mint,190],[9,12,cold,175]]
 // Staggered chicanes narrow each service passage to about 2.4 metres.
 function bend(name,x,z,w,d,tint,level=0){
  const r=add(name,x,z,w,d,tint,level,0,5),across=w>d,L=Math.max(w,d)
  r.type=1;r.clearance=3.15
  const pt=(a,b)=>across?[a,b]:[b,a]
  for(const reverse of [false,true]){
   const path=L>12?[[3.35,0],[6.8,0],[5.3,2.15],[4.2,2.15]]:
    across?[[3.2,0],[L*.54,0],[L*.54-.65,1.24],[3.6,1.24]]:[[0,0],[4.35,0],[3,1.85],[1.6,1.85]]
   solid(r,path.map(([a,b])=>pt(reverse?L-a:a,reverse?4-b:b)),0,97)
  }
  if(across){
   const b=(name==='Blue elbow'||name==='Steam bypass')?0:4
   for(const a of [0,L]){
    const v=a?L-1.85:1.85
    solid(r,[[a,b],[v,b],[a,b?2.15:1.85]],0,29)
   }
  }
  run(r,...pt(0,1.7),...pt(L,.55),256)
  r.lights=[[...pt(L*.28,2),tint,158],[...pt(L*.72,2),tint,165]]
  return r
 }
 const north=add('North rise',34,37,3,10,cold,0,4);north.flight=2
 const south=add('South slope',75,63,3,10,hot,0,3);south.flight=1
 const nt=bend('Blue elbow',34,33,10,4,cold,1),nr=bend('Filter return',40,37,4,10,gold,1)
 const st=bend('Copper elbow',69,73,9,4,hot,1),sr=bend('Relay return',69,63,4,10,cold,1)
 const low=bend('Drain bypass',39,66,15,4,mint),high=bend('Steam bypass',58,40,15,4,hot)
 function neck(name,x,z,d,tint,flip){
  const r=add(name,x,z,3,d,tint,0,0,5);r.type=1
  const u=flip?3:0
  solid(r,[[u,.4],[u,d-.4],[flip?2.38:.62,d/2]],0,129)
  return r
 }
 const sw=neck('Drain inlet',39,61,5,mint,false),se=neck('Drain outlet',51,63,3,mint,true)
 const nw=neck('Steam inlet',58,44,3,hot,false),ne=neck('Steam outlet',70,44,5,hot,true)
 const links=(typeof module==='undefined'?layout:require('./layout'))(p).links
 for(const d of links)rooms[d.i].edges[d.key]={mode:2}
 function join(a,b,w=3,offset=0){
  const d=links.find(e=>rooms[e.i]===a&&rooms[e.j]===b||rooms[e.i]===b&&rooms[e.j]===a)
  if(!d)throw Error(a.name+' / '+b.name)
  rooms[d.i].edges[d.key]={mode:0,width:w,offset}
 }
 function chain(...rs){for(let i=1;i<rs.length;i++)join(rs[i-1],rs[i])}
 chain(intake,north,nt);join(nt,nr,3,1);join(nr,filter,3,0)
 chain(heat,south,st);join(st,sr,3,1);join(sr,desk)
 chain(intake,sw,low,se,pump,nw,high,ne,heat)
 join(intake,west,3,4);join(west,pump,3,2);join(filter,west,3,2)
 join(heat,east,3,1);join(east,pump,3,2);join(desk,east,3,3)
 return p
}
if(typeof module!=='undefined')module.exports.blowdown=blowdown
