const fs=require('fs')
function edit(file,fn){fs.writeFileSync(file,fn(fs.readFileSync(file,'utf8').replaceAll('\r','')))}
edit('index.html',s=>s.replace('</style>',`dialog{background:#171f2b;color:white;border:1px solid #456078;border-radius:10px}dialog::backdrop{background:#030914cf}dialog img{display:block;width:min(78vw,116vh);margin-bottom:12px}dialog a{color:#74ead1;margin:0 18px}nav{max-width:94%}#capture{color:#97e7cf}#lighting input{height:36px}</style>`).replace('</nav>',' <button id="capture">Engine view</button></nav>').replace('<h3>Design with',`<h3>Freeform geometry</h3><section><label>Height (m)<input type="number" id="rise" value="1.1" min="0" step=".1"></label><button id="solid">Draw solid</button><button id="finish">Finish</button><button id="cancel">Cancel</button></section><p>Click corners inside this room. Use 0 for full height. Close the outline or press Finish.</p>
<h3>Lighting &amp; surfaces</h3><section id="lighting"></section><section><button id="lamp">Fixtures</button><button id="resetLight">Reset</button></section><p>Click to place or remove ceiling fixtures. Automatic lighting uses ambient -1 and radius 0.</p>
<h3>Design with`).replace('<script src="layout.js"',`<dialog id="result"><img id="photo" alt="Native game view"><button id="closeShot">Back to editor</button><a download="MapStudio.bmp" id="imageLink">Save image</a></dialog><script src="detail.js"></script><script src="layout.js"`).replace('<script src="io.js"', '<script src="tools.js"></script><script src="io.js"'))
edit('app.js',s=>s.replace(' let r=room()\n for(const [key',` let r=room()
 if(owner!==r)cancelTool()
 inspector(r)
 for(const [key`).replace(' const W=canvas.width',` if(mode==='solid')$('help').textContent='Quarter-metre snap / '+sketch.length+' corners / Click first point to close'
 if(mode==='light')$('help').textContent='Click to toggle fixtures / Cancel to leave this tool'
 for(let [id,t] of [['lamp','light'],['solid','solid']])$(id).classList.toggle('on',mode===t)
 const W=canvas.width`).replace(' c.restore()',' planDetails();c.restore()').replace(' canvas.setPointerCapture',' if(mode)return toolClick(e)\n canvas.setPointerCapture').replace('()=>{walk=false;post=', '()=>{cancelTool();walk=false;post=').replace('()=>{walk=post=false','()=>{cancelTool();walk=post=false').replace('for(let a of p.rooms)if(a.theme>=variantCount(p.style))a.theme=0;',`for(let a of p.rooms){if(a.theme>=variantCount(p.style))a.theme=0;if(a.surfaces)a.surfaces=a.surfaces.map(v=>v>=variantCount(p.style)?-1:v)}`))
edit('walk.js',s=>s.replace('  initRenderer()', '  cancelTool();initRenderer()').replace(' let solid=[],glass=[]',' let solid=[],glass=[],lit=null').replace('  for(let v of [a,b,c,d])','  for(let v of [a,b,c,d])').replace('  for(let v of [a,b,c,a,c,d])',`  if(lit&&lit.tint)rgb=rgb.map((v,i)=>v*parseInt(lit.tint.slice(i*2+1,i*2+3),16)/255*(lit.power??100)/100)
  for(let v of [a,b,c,a,c,d])`).replace('  let {x,z}=r','  lit=r;let {x,z}=r').replace('   for(let a=x+1;',`   if(r.lights?.length){for(let [a,b] of r.lights)slab(x+a-.5,z+b-.5,x+a+.5,z+b+.5,top-.025,[1,1,.93])}
   else for(let a=x+1;`).replace('  let r=p.rooms[i],y=', '  lit=p.rooms[i];let r=p.rooms[i],y=').replace(' for(let {vertical,line,l,r,i,j,f,door}',` lit=null
 for(let s of g.shapes){
  let r=p.rooms[s.i],y=(r.level||0)*4,t=y+(s.cm?s.cm/100:height(r))
  for(let [i,[x,z]] of s.points.entries()){
   let [u,v]=s.points[(i+1)%s.points.length]
   wall(x,z,u,v,y,t,shade(accent,.43+.18*Math.abs(u-x)/Math.hypot(u-x,v-z)))
  }
  for(let [a,b,c] of s.tris){
   const pt=i=>[s.points[i][0],t,s.points[i][1]]
   quad(pt(a),pt(b),pt(c),pt(c),shade(accent,.8))
  }
 }
 for(let {vertical,line,l,r,i,j,f,door}`).replace(' if(g.objects.some(o=>o.i===i',' if(g.shapes.some(s=>s.i===i&&inside(s,x,z)))return\n if(g.objects.some(o=>o.i===i'))
edit('controls.test.js',s=>s.replace("'app','walk'","'app','walk','tools'"))
