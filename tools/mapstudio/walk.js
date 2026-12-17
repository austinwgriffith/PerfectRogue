let gl,program,buffer,solidCount,totalCount,ride=null
let cars={},call=null
function useCar(){
 if(ride!==null||call)return
 if(p.rooms[cam.i].kind===5){ride=2*(p.rooms[cam.i].level||0)+1-cam.f;msg('Riding to level '+(ride+1));return}
 const door=g.doors.find(d=>d.lift&&d.f===cam.f&&(d.i===cam.i||d.j===cam.i)&&Math.abs((d.vertical?cam.x:cam.z)-d.line)<2.5&&Math.abs((d.vertical?cam.z:cam.x)-(d.l+d.r)/2)<2)
 if(!door)return msg('Stand closer to the lift doors')
 const i=door.i===cam.i?door.j:door.i
 if(cars[i]===landing(p.rooms[i],cam.f))return msg('Lift ready. Step inside and press E.')
 call={i,f:cam.f};msg('Lift called')
}
const scene=$('scene')
let swatchTexture
function uploadAtlas(){
 swatchTexture??=gl.createTexture()
 gl.bindTexture(gl.TEXTURE_2D,swatchTexture)
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR)
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR)
 if(atlas)gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,atlas)
 else gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array([255,255,255,255]))
}
function initRenderer(){
 if(program)return
 gl=scene.getContext('webgl',{antialias:true})
 if(!gl)throw Error('Walk 3D requires WebGL')
 function shader(type,source){
  let s=gl.createShader(type);gl.shaderSource(s,source);gl.compileShader(s)
  if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(s))
  return s
 }
 const vs=shader(gl.VERTEX_SHADER,`
 attribute vec3 pos;
 attribute vec3 surfaceUV;
 attribute vec4 color;
 uniform vec3 eye;
 uniform vec4 rot;
 uniform float aspect;
 varying vec4 tint;
 varying vec3 world;
 varying vec3 uv;
 void main(){
  vec3 v=pos-eye;
  float front=v.x*rot.x+v.z*rot.y;
  float z=front*rot.z+v.y*rot.w;
  gl_Position=vec4((v.z*rot.x-v.x*rot.y)*1.12/aspect,(v.y*rot.z-front*rot.w)*1.12,z*1.0006-.081,z);
  world=pos;tint=color;uv=surfaceUV;
 }`)
 const fs=shader(gl.FRAGMENT_SHADER,`
 precision highp float;
 uniform sampler2D tiles;
 uniform vec3 skyColor;
 varying vec4 tint;
 varying vec3 world;
 varying vec3 uv;
 uniform vec3 eye;
 void main(){
  vec3 d=abs(fract(world+.5)-.5);
  float edge=min(max(d.x,d.y),min(max(d.z,d.y),max(d.x,d.z)));
  float light=.86+.14*cos(world.x*1.57)*cos(world.z*1.57);
  float fog=exp(-.025*distance(eye,world));
  vec3 rgb=tint.rgb*(edge<.018?.63:light);
  if(uv.z>0.5){
   float k=floor(uv.z+.5)-1.;
   vec2 tile=vec2(mod(k,16.),floor(k/16.));
   rgb=texture2D(tiles,(tile+(fract(uv.xy)*63.+.5)/64.)/16.).rgb*tint.rgb;
  }
  gl_FragColor=vec4(mix(skyColor,rgb,fog),tint.a);
 }`)
 let pr=gl.createProgram();gl.attachShader(pr,vs);gl.attachShader(pr,fs);gl.linkProgram(pr)
 if(!gl.getProgramParameter(pr,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(pr))
 program=pr;gl.useProgram(program);gl.enable(gl.DEPTH_TEST)
 buffer=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,buffer)
 for(let [key,n,offset] of [['pos',3,0],['color',4,12],['surfaceUV',3,28]]){
  let loc=gl.getAttribLocation(program,key);gl.enableVertexAttribArray(loc);gl.vertexAttribPointer(loc,n,gl.FLOAT,false,40,offset)
 }
 uploadAtlas()
 gl.clearColor(.065,.1,.18,1);gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA)
}
let pickFaces=[]
function mesh(){
 pickFaces=[];let target=null,face=null
 let solid=[],glass=[],lit=null
 function quad(a,b,c,d,rgb,alpha=1){
  const owner=target?p.rooms[target.i].solids[target.index]:lit
  const paint=face==null?null:owner?.paint?.[face]
  if(alpha===1)pickFaces.push([a,b,c,d,target,face,lit])
  if(lit&&lit.tint)rgb=rgb.map((v,i)=>v*parseInt(lit.tint.slice(i*2+1,i*2+3),16)/255*(lit.power??100)/100)
  for(let v of [a,b,c,a,c,d]){
   let x=0,z=0,color=rgb
   if(paint){
    if(target&&face===1){x=Math.hypot(v[0]-a[0],v[2]-a[2]);z=a[1]-v[1]}
    else if(face>=2&&!target){x=(face<4?v[2]:v[0])-56;z=-v[1]}
    else{x=v[0]-56;z=v[2]-56}
    for(let k=0;k<paint.turn;k++){const tmp=x;x=-z;z=tmp}
    x=(x*100+paint.u)/paint.scale;z=(z*100+paint.v)/paint.scale
    color=[0,1,2].map(j=>parseInt((lit.tint||'#ffffff').slice(1+2*j,3+2*j),16)/255*(lit.power??100)/100)
   }
   if(lit?.lights?.length&&face!=null){
    const sum=[0,0,0];let weight=0
    for(const [lx,lz,tint='#ffffff',power=100,range] of lit.lights){
     const d=Math.hypot(v[0]-lit.x-lx,v[2]-lit.z-lz)/(range/100||lit.reach/100||4)
     const k=(power/100/(1+d*d))**2
     weight+=k;for(let j=0;j<3;j++)sum[j]+=k*parseInt(tint.slice(j*2+1,j*2+3),16)/255
    }
    color=color.map((q,j)=>q*(weight?sum[j]/weight:0.2))
   }
   ;(alpha===1?solid:glass).push(...v,...color,alpha,x,z,paint?.id||0)
  }
 }
 function wall(x,z,u,v,y,top,color,alpha){
  if(top>y)quad([x,y,z],[u,y,v],[u,top,v],[x,top,z],color,alpha)
 }
 function slab(x,z,u,v,y,color,alpha){quad([x,y,z],[u,y,z],[u,y,v],[x,y,v],color,alpha)}
 const accent=colors[p.style].slice(1).match(/../g).map(s=>parseInt(s,16)/255)
 const shade=(rgb,s)=>rgb.map(v=>v*s)
 for(let [i,r] of p.rooms.entries()){
  lit=r;let {x,z}=r,u=x+r.w,v=z+r.d,y=elevation(r),top=y+height(r)
  const tile=shade(accent,.31+(r.theme||0)*.025)
  let corner=(a,b)=>[a,surface(r,a,b,r.level||0),b]
  face=ramp(r)&&r.flight===2?null:0
  if(ramp(r)&&r.flight===2){
   const east=r.kind<=2,forward=r.kind%2===1,n=2*(east?r.w:r.d)
   const pt=(step,side,h)=>{
    const t=forward?step/n:1-step/n
    return [x+r.w*(east?t:side),y+h,z+r.d*(east?side:t)]
   }
   let previous=0
   for(let j=0;j<=n;j++){
    const h=(upper(r)-y)*(j===n?1:(j+.5)/n)
    quad(pt(j,0,previous),pt(j,1,previous),pt(j,1,h),pt(j,0,h),shade(tile,.65))
    if(j<n)quad(pt(j,0,h),pt(j,1,h),pt(j+1,1,h),pt(j+1,0,h),tile)
    previous=h
   }
  }else if(r.kind!==5)quad(corner(x,z),corner(u,z),corner(u,v),corner(x,v),tile)
  face=null
  if(r.kind>=8){
   let ns=r.kind===8
   let edge=ns?[x,z+.5,u,z+.5]:[x+.5,z,x+.5,v]
   for(let shift of [0,1]){
    let face=ns?[x,z+shift,u,z+shift]:[x+shift,z,x+shift,v]
    wall(...face,y,y+.8,tile);wall(...face,y+2.75,top,tile)
   }
   wall(...edge,y+.8,y+2.75,[.45,.85,1],.45)
  }
  if(r.kind===6)slab(x,z,u,v,upper(r),[.36,.85,.98],.37)
  if(r.kind===5)slab(x,z,u,v,cars[i],[.95,.58,.15])
  if(r.kind!==7){
   face=1;slab(x,z,u,v,top,[.21,.25,.31]);face=null
   if(r.lights?.length){for(let [a,b] of r.lights)slab(x+a-.5,z+b-.5,x+a+.5,z+b+.5,top-.025,[1,1,.93])}
   else for(let a=x+1;a<u;a+=4)for(let b=z+1;b<v;b+=4)slab(a-.55,b-.14,a+.55,b+.14,top-.025,[1,1,.93])
  }
 }
 for(let [x,z,u,v,h,i,f] of g.walls){
  lit=p.rooms[i];let r=p.rooms[i],y=landing(r,f),top=partTop(r,f)
  let color=shade(accent,(x===u?.55:.68)+.035*(r.theme||0))
  face=x===u?(x===r.x?2:3):(z===r.z?4:5)
  wall(x,z,u,v,y,top,color);face=null
  let dx=x===u?(x===r.x?.015:-.015):0,dz=z===v?(z===r.z?.015:-.015):0
  wall(x+dx,z+dz,u+dx,v+dz,y+.04,y+.23,[.11,.15,.2])
  wall(x+dx,z+dz,u+dx,v+dz,top-.41,top-.29,accent)
 }
 lit=null
 for(let s of g.shapes){
  target=s;lit=p.rooms[s.i]
  const y=elevation(lit)
  const pt=(i,under=false)=>{
   const [x,z]=s.points[i]
   return [x,y+(under?s.bottom:solidHeight(s,x,z)),z]
  }
  const color=cam.fly&&lit.solids[s.index]===chosen?[1,.76,.3]:accent
  face=1
  for(let [i,[x,z]] of s.points.entries()){
   const j=(i+1)%s.points.length,[u,v]=s.points[j]
   quad(pt(i,true),pt(j,true),pt(j),pt(i),shade(color,.43+.18*Math.abs(u-x)/Math.hypot(u-x,v-z)))
  }
  for(let [a,b,c] of s.tris){
   face=0
   if(s.cm||s.slope||lit.kind===7)quad(pt(a),pt(b),pt(c),pt(c),shade(color,.8))
   face=2
   if(s.bottom)quad(pt(a,true),pt(b,true),pt(c,true),pt(c,true),shade(color,.33))
  }
 }
 face=target=lit=null
 for(let {vertical,line,l,r,i,j,f,door,walkout} of g.doors){
  const a=p.rooms[i],b=p.rooms[j],y=landing(a,f)
  let ceiling=o=>walkout?elevation(o)+height(o):partTop(o,f)
  const coords=vertical?[line,l,line,r]:[l,line,r,line]
  wall(...coords,Math.min(ceiling(a),ceiling(b)),Math.max(ceiling(a),ceiling(b)),[.24,.29,.33])
  if(door>=2){
   const car=a.kind===5?i:j
   if(cars[car]!==y)wall(...coords,y,Math.min(ceiling(a),ceiling(b)),[.32,.44,.48])
  }else if(door)wall(...coords,y,y+2.7,[.96,.66,.29],.4)
 }
 for(let {i,x,z,hx,hz,h,id} of g.objects){
  let y=elevation(p.rooms[i]),a=x-hx,b=z-hz,u=x+hx,v=z+hz
  let col=id===-1?[.4,.48,.57]:id===-2?[.1,1,.6]:id===-3?[1,.22,.2]:[.86,.54,.31]
  slab(a,b,u,v,y+h,col)
  for(let edge of [[a,b,u,b],[a,v,u,v],[a,b,a,v],[u,b,u,v]])wall(...edge,y,y+h,shade(col,edge[0]===edge[2]?.62:.82))
 }
 solidCount=solid.length/10;totalCount=solidCount+glass.length/10
 gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(solid.concat(glass)),gl.STATIC_DRAW)
}
function render(w,h){
 if(scene.width!==w||scene.height!==h){scene.width=w;scene.height=h}
 const sky=[[.055,.08,.13],[.4,.7,1],[0,0,0],[0,.06,.25],[.27,.63,1],[.61,.18,.12],[.18,.24,.38]][p.sky||0]
 gl.clearColor(...sky,1);gl.uniform3f(gl.getUniformLocation(program,'skyColor'),...sky)
 gl.viewport(0,0,w,h);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT)
 gl.uniform3f(gl.getUniformLocation(program,'eye'),cam.x,cam.y+1.65,cam.z)
 gl.uniform4f(gl.getUniformLocation(program,'rot'),Math.cos(cam.a),Math.sin(cam.a),Math.cos(cam.pitch),Math.sin(cam.pitch))
 gl.uniform1f(gl.getUniformLocation(program,'aspect'),w/h)
 gl.disable(gl.BLEND);gl.drawArrays(gl.TRIANGLES,0,solidCount)
 gl.enable(gl.BLEND);gl.depthMask(false);gl.drawArrays(gl.TRIANGLES,solidCount,totalCount-solidCount);gl.depthMask(true)
}
function move(x,z){
 let i=cam.i,r=p.rooms[i],f=ramp(r)?(r.level||0)+Number(surface(r,x,z,0)>=(upper(r)+elevation(r))/2):cam.f
 if(x<r.x||z<r.z||x>=r.x+r.w||z>=r.z+r.d){
  let door=g.doors.find(d=>(d.f===f||d.walkout)&&(d.i===i||d.j===i)&&
    (d.vertical?Math.abs(x-d.line)<.25&&z>d.l+.2&&z<d.r-.2:Math.abs(z-d.line)<.25&&x>d.l+.2&&x<d.r-.2))
  if(!door||door.pane)return
  i=door.i===i?door.j:door.i;r=p.rooms[i]
  if(door.walkout)f=Number(r.kind===6&&cam.y>=upper(r)-.2)
  if(r.kind===5&&cars[i]!==landing(p.rooms[i],f)){msg('Press E to call the lift');return}
  if(x<r.x||z<r.z||x>=r.x+r.w||z>=r.z+r.d)return
 }
 let ground=surface(r,x,z,f),roof=r.kind===7?Infinity:elevation(r)+height(r)
 for(const s of g.shapes)if(s.i===i&&inside(s,x,z)){
  const base=elevation(r),top=base+solidHeight(s,x,z)
  if(top<=cam.y+.33)ground=Math.max(ground,top)
  else if(s.bottom)roof=Math.min(roof,base+s.bottom)
  else return
 }
 if(roof-ground<1.85)return
 if(g.objects.some(o=>o.i===i&&o.id>=-1&&Math.abs(o.x-x)<o.hx+.21&&Math.abs(o.z-z)<o.hz+.21))return
 if(g.walls.some(([a,b,u,v,h,j,k])=>j===i&&f===k&&x>a-.18&&x<u+.18&&z>b-.18&&z<v+.18))return
 const changed=f!==cam.f
 Object.assign(cam,{i,f,x,z,y:ground})
 if(changed)mesh()
 return true
}
$('walk').onclick=()=>{
 if(g.errors.length)return msg(g.errors[0])
 try{
  if(room().kind>=8)return msg('Select a walkable room to begin')
  cancelTool();initRenderer()
  let r=room();ride=call=null;cars={}
  p.rooms.forEach((a,i)=>{if(a.kind===5)cars[i]=i===sel?landing(a,floor):elevation(a)})
  cam={i:sel,x:r.x+r.w/2,z:r.z+r.d/2,a:-Math.PI/2,pitch:-.12,f:floor}
  cam.y=surface(r,cam.x,cam.z,floor)
  if(g.shapes.some(s=>s.i===sel&&s.bottom<1.85&&inside(s,cam.x,cam.z))||g.objects.some(o=>o.i===sel&&o.id>=-1&&Math.abs(o.x-cam.x)<o.hx+.2&&Math.abs(o.z-cam.z)<o.hz+.2)){
   let found=false
   for(let x=r.x+.5;x<r.x+r.w&&!found;x++)for(let z=r.z+.5;z<r.z+r.d;z++){
    if(move(x,z)){found=true;break}
   }
   if(!found)throw Error('No clear preview start in this room')
  }
  mesh();walk=true;draw()
 }catch(e){walk=false;draw();msg(e.message)}
}

onkeydown=e=>{
 if(['INPUT','TEXTAREA','SELECT'].includes(e.target.tagName))return
 if(walk&&!cam.fly&&e.code==='KeyE'&&!e.repeat)useCar()
 if(e.key==='Escape')$('plan').click()
 if(e.ctrlKey&&e.key==='s'){e.preventDefault();$('save').click()}
 if(e.ctrlKey&&e.key==='z')$('undo').click()
 keys[e.code]=1
}
onkeyup=e=>keys[e.code]=0
onblur=()=>{keys={};drag=null}
let last=0
function frame(now){
 let dt=Math.min(.05,(now-last)/1000);last=now
 if(walk){
  const axis=(a,b)=>(keys[a]||0)-(keys[b]||0)
  let f=axis('KeyW','KeyS'),s=axis('KeyD','KeyA'),t=axis('ArrowRight','ArrowLeft')
  if(cam.fly){
   const up=axis('KeyE','KeyQ'),speed=dt*(keys.ShiftLeft?10:4)
   if(f||s||t||up){
    cam.a+=dt*t*2.1;cam.y+=speed*up
    cam.x+=speed*(Math.cos(cam.a)*f-Math.sin(cam.a)*s)
    cam.z+=speed*(Math.sin(cam.a)*f+Math.cos(cam.a)*s)
    draw()
   }
  }else if(call){
   const {i,f}=call
   cars[i]+=clamp(landing(p.rooms[i],f)-cars[i],-dt*3,dt*3)
   if(cars[i]===landing(p.rooms[i],f)){call=null;msg('Lift ready. Step inside and press E.')}
   mesh();draw()
  }
  if(cam.fly){requestAnimationFrame(frame);return}
  if(ride!==null){
   cam.y+=clamp(landing(p.rooms[cam.i],ride)-cam.y,-dt*3,dt*3)
   cars[cam.i]=cam.y
   if(cam.y===landing(p.rooms[cam.i],ride)){cam.f=ride;ride=null;msg('Level '+(cam.f+1)+' / Lift open')}
   mesh();draw()
  }else if(f||s||t){
   cam.a+=dt*t*2.1
   let x=cam.x+dt*4*(Math.cos(cam.a)*f-Math.sin(cam.a)*s),z=cam.z+dt*4*(Math.sin(cam.a)*f+Math.cos(cam.a)*s)
   move(x,cam.z)
   move(cam.x,z)
   draw()
  }
 }
 requestAnimationFrame(frame)
}
requestAnimationFrame(frame)


$('fly').onclick=()=>{
 if(!walk)$('walk').click()
 if(!walk)return
 cam.fly=true;call=ride=null;mesh();draw()
}
// Invert the preview projection and select the closest opaque triangle.
function pickSurface(e){
 const u=(2*e.offsetX-scene.clientWidth)/scene.clientHeight/1.12
 const v=(1-2*e.offsetY/scene.clientHeight)/1.12
 const f=Math.cos(cam.pitch)-v*Math.sin(cam.pitch)
 const dir=[f*Math.cos(cam.a)-u*Math.sin(cam.a),Math.sin(cam.pitch)+v*Math.cos(cam.pitch),f*Math.sin(cam.a)+u*Math.cos(cam.a)]
 const eye=[cam.x,cam.y+1.65,cam.z]
 const sub=(a,b)=>a.map((x,i)=>x-b[i]),dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
 const vec=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
 let nearest=Infinity,hit=null
 for(const [a,b,c,d,target,face,lit] of pickFaces){
  const origin=sub(eye,a)
  for(const [p,q] of [[b,c],[c,d]]){
   const ab=sub(p,a),ac=sub(q,a),h=vec(dir,ac),det=dot(ab,h)
   if(Math.abs(det)<1e-8)continue
   const u=dot(origin,h)/det,k=vec(origin,ab),v=dot(dir,k)/det,t=dot(ac,k)/det
   if(u>=0&&v>=0&&u+v<=1&&t>.04&&t<nearest){nearest=t;hit=painting&&face!=null?{face,i:p.rooms.indexOf(lit),index:target?.index}:target}
  }
 }
 return hit
}
scene.oncontextmenu=e=>e.preventDefault()
scene.onpointerdown=e=>{
 drag={turn:cam.a,pitch:cam.pitch,mx:e.clientX,my:e.clientY}
 scene.setPointerCapture(e.pointerId)
 if(!cam.fly||e.button>0)return
 const hit=pickSurface(e)
 if(!hit)return
 if(painting){drag=null;return finishFace(hit.i,hit.face,hit.index,e.shiftKey)}
 sel=hit.i;floor=room().level||0;fillShape(room().solids[hit.index])
 drag.extrude=chosen;drag.top=chosen.cm||Math.round(height(room())*100)
 mesh();draw()
}
scene.onpointerup=e=>{
 if(!drag?.extrude||!walk||!cam.fly)return
 if(!drag.changed){enterEdit();$('geoTitle').scrollIntoView?.()}
 else{const eye=cam;refresh();cam=eye;walk=true;mesh();draw()}
 drag=null
}
function extrudeShape(dy){
 if(Math.abs(dy)<4&&!drag.changed)return
 const ceiling=Math.round(height(room())*100)
 const h=clamp(drag.top-Math.round(dy/8)*snapSize(),(chosen.base||0)+1,ceiling)
 if(!drag.changed){record();drag.changed=true}
 chosen.cm=h===ceiling?0:h
 $('rise').value=chosen.cm/100
 g=layout(p);mesh();draw();msg('Top '+h+' cm • '+room().name)
}
