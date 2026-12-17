const fs=require('fs')
function edit(file,fn){fs.writeFileSync(file,fn(fs.readFileSync(file,'utf8').replaceAll('\r','')))}
edit('layout.js',s=>s.replace(' return {doors,walls',` const detail=(typeof module==='undefined'?details:require('./detail'))(rooms,style,errors,objects)
 return {shapes:detail.shapes,doors,walls`).replace('...posts].map','...posts,...detail.rows].map'))
edit('server.js',s=>s.replace("'layout.js',","'layout.js','detail.js','tools.js',").replace("  if(route==='save')",`  if(route==='capture'){
   build(project)
   const image=require('./engine')(JSON.parse(data).camera)
   res.setHeader('Content-Type','image/bmp')
   return res.end(image)
  }
  if(route==='save')`))
edit('test.js',s=>s.replace("['walk.js'","['detail.js','tools.js','walk.js'"))
edit('controls.test.js',s=>s.replace("['layout'","['detail','layout'"))
edit('arena.js',s=>s.replace(' rooms[0].edges',` Object.assign(rooms[0],{power:125,tint:'#cdeaff',reach:430,surfaces:[2,1,0],
  lights:[[3,3],[9,4],[15,4],[21,3]],solids:[
   {points:[[7,6],[8,5],[10,5],[10,6],[8,6.5]],cm:105},
   {points:[[14,5],[16,5],[17,6],[16,6.5],[14,6]],cm:105}]})
 Object.assign(rooms[7],{tint:'#ffd2a3',power:118,ambient:32})
 rooms[0].edges`))
