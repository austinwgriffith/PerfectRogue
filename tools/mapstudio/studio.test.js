const fs=require('fs'),cp=require('child_process'),assert=require('assert'),path=require('path')
process.chdir(__dirname)
const dir=path.resolve('preview/engine')
const out=path.resolve('preview/catalog-test')
fs.mkdirSync(out,{recursive:true})
const catalog=require('./catalog')(dir,out)
const project=require('./arena').workshop(true)
project.rooms[0].props.length=1; project.rooms.at(-1).props=[]
project.sky=6;project.authored=true
project.rooms[0].props.push([4,10,-3,2],[5,11,-4,3],[12,11,-5,0],[2,2,-8,0],[8,12,-9,0])
if(process.argv.includes('--plain')){project.authored=false;project.rooms[0].props.length=1}
if(process.argv.includes('--no-ladder'))delete project.rooms[0].solids[1].ladder
if(process.argv.includes('--no-events'))project.rooms[0].props.length=4
project.rooms[0].props.push([8,10,-12,0],[10,11,-10,0],[9,12,-11,0])
project.rooms[0].edges={'Bridge hall/Lower foyer/0':{mode:1,locked:2}}
const g=require('./layout')(project)
assert.deepStrictEqual(g.errors,[])
console.log(cp.execFileSync(path.resolve('builder.exe'),[],{cwd:out,input:g.input,encoding:'utf8'}))
assert(require('zlib').inflateRawSync(fs.readFileSync(out+'/Ump_setupgrid5Z').subarray(5)).length>=256)
fs.copyFileSync('../../../PerfectRogue-Studio.exe',dir+'/PerfectRogue-Studio.exe')
for(const i of [1,96]){
 const name='Studio Test '+i
 catalog.change(i,catalog.list()[i-1],name,project)
 assert.deepStrictEqual(JSON.parse(catalog.open(i)),project)
 const id='0x'+(159+i).toString(16)
 fs.writeFileSync(dir+'/studio.txt','-50 0 450 180 0 studioBase\n350 800 -2450 0 0 studioTop\n')
 const r=cp.spawnSync(dir+'/PerfectRogue-Studio.exe',['--no-sound','--log','--skip-intro','--boot-stage',id,'--stage-shots','studio.txt'],{cwd:dir,timeout:25000,windowsHide:true})
 const log=fs.readFileSync(dir+'/pd.log','utf8')
 console.log(r.status,log.split('\n').filter(l=>/spawnconfig:|Studio mission|custom levels:|stage shots:|RESULT stage-shots/.test(l)).slice(-7))
 assert.equal(r.status,0)
 if(project.authored)assert(log.includes('Studio trigger 4 activated'))
 if(project.authored)assert(log.includes('in force: 1 guard, 1 hunter, 1 objective, 1 escape'))
 assert(log.includes(name)&&log.includes('stage-shots passed 2 failed 0'))
 catalog.change(i,name,'',project)
}
