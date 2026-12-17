// Exercise the actual native dialog handlers against the isolated HTTP server.
const vm=require('vm'),fs=require('fs'),assert=require('assert/strict')
module.exports=async function(url,base,project){
 const controls={},ctx=new Proxy({},{get:()=>()=>{}})
 function node(){return {
  children:[],selectedIndex:0,append(el){this.children.push(el)},
  replaceChildren(...a){this.children=a;this.selectedIndex=0},
  get value(){return this.children.length?this.children[this.selectedIndex]?.value||'':this.text||''},
  set value(v){this.text=String(v);if(this.children.length)this.selectedIndex=this.children.findIndex(el=>el.value===String(v))},
  getContext:()=>ctx,showModal(){},close(){},click(){},width:1000,height:565
 }}
 const $=id=>controls[id]??=node()
 let zip
 const env={$,base,p:project,keys:{},document:{createElement:node},Option:class{constructor(t,v){this.value=String(v)}},confirm:()=>true,
  URL:{createObjectURL(b){zip=b},revokeObjectURL(){}},setTimeout(){},btoa,
  fetch:(route,options={})=>fetch(url+'/'+route,{...options,headers:{...options.headers,Origin:url}})}
 vm.runInNewContext(fs.readFileSync('native-ui.js','utf8'),env)
 await $('importTiles').onclick()
 await $('bundle').onclick()
 assert(zip,$('nativeStatus').textContent)
 const open=()=> $('nativeInput').onchange({target:{files:[{name:'sample.zip',size:zip.size,arrayBuffer:()=>zip.arrayBuffer()}]}})
 await open()
 assert.equal($('nativeWorkspace').hidden,false,$('nativeStatus').textContent)
 assert.equal($('nativeProject').hidden,false)
 $('nativeType').value='Vertex';$('nativeType').onchange()
 const red=()=>$('nativeFields').children[5].children[0]
 const before=red().value
 red().value=before==='55'?56:55;red().onchange()
 const after=red().value
 assert.notEqual(before,after)
 $('nativeUndo').onclick();assert.equal(red().value,before)
 $('nativeRedo').onclick();assert.equal(red().value,after)
 await $('nativeWalk').onclick();assert.equal($('nativeStatus').textContent,'started walk')
 await $('nativeExport').onclick();await open()
 assert.equal($('nativeProject').hidden,true,$('nativeStatus').textContent)
 $('nativeType').value='Vertex';$('nativeType').onchange()
 assert.equal(red().value,after)
 console.log('Native dialog open, edit, undo, redo, preview dispatch and ZIP reimport passed')
}
