// Inspect the exported collision tiles, independently of the floor plan.
const fs=require('fs'),zlib=require('zlib')
module.exports=function audit(project,g,dir){
 const buf=zlib.inflateRawSync(fs.readFileSync(dir+'/bg_grid5_tilesZ').subarray(5))
 const rooms=project.rooms.map((r,i)=>{
  const planes=[]
  for(let j=buf.readUInt32BE(8+i*4),end=buf.readUInt32BE(12+i*4);j<end;){
   const n=buf[j+1]
   if(n<3||j+14+n*6>end)throw Error('Invalid collision tile in '+r.name)
   if(buf.readUInt16BE(j+2)&4){
    const pts=Array.from({length:n},(_,k)=>[0,2,4].map(x=>buf.readInt16BE(j+14+k*6+x)))
    planes.push([0,1,2].map(k=>[Math.min(...pts.map(p=>p[k])),Math.max(...pts.map(p=>p[k]))]))
   }
   j+=14+n*6
  }
  return planes
 })
 const missing=[],blocked=[]
 for(const [x,z,u,v,h,i,f] of g.walls){
  const r=project.rooms[i]
  if(r.kind||r.open)continue
  for(let k=0;k<Math.abs(x-u)+Math.abs(z-v);k++){
   const pos=[(x-56+(x===u?0:k+.5))*100,require('./layout').cmY(r,f)+140,(z-56+(z===v?0:k+.5))*100]
   if(!rooms[i].some(a=>a.every(([lo,hi],dim)=>lo<=pos[dim]&&pos[dim]<=hi)))missing.push([r.name,pos])
  }
 }
 for(const d of g.doors){
  if(d.pane||d.lift)continue
  let free=false
  for(let t=d.l+.4;t<d.r-.35;t+=.2){
   const x=d.vertical?d.line:t,z=d.vertical?t:d.line
   if(!rooms[d.i].concat(rooms[d.j]).some(([a,b,c])=>b[0]<require('./layout').cmY(project.rooms[d.i],d.f)+180&&b[1]>require('./layout').cmY(project.rooms[d.i],d.f)+30&&
    a[0]-33<=(x-56)*100&&a[1]+33>=(x-56)*100&&c[0]-33<=(z-56)*100&&c[1]+33>=(z-56)*100)){free=true;break}
  }
  if(!free)blocked.push(d.key)
 }
 return {missing,blocked,planes:rooms.map(r=>r.length)}
}
