const layout=require('./layout')
const guide=`Return a single JSON object containing the complete modified Map Studio project. No Markdown. Preserve unaffected IDs, links, rooms, objects, settings and metadata. Do not include code, instructions or prose. Use compact human-scaled rooms. Keep existing style. Use at most 48 rooms, no overlapping volumes. Room fields name, x,z,w,d,h integer metres between 1 and 111, minimum w,d,h 3. h up to 10, h 4 includes a slab. pillars are [column,row]. level 0,1,2 are plan layers. Optional elevation (absolute floor), upper (absolute upper landing of a span), clearance (headroom above highest floor) are in metres to 0.01m precision. Default elevation is level times 4, upper is elevation plus 4. Match connected landing heights. Touching edges of 2m or more connect automatically. kind 0 ordinary, 1 east,2 west,3 south,4 north ramp starting at level 0 or 1 rising to upper over 8m minimum to next storey. flight 1 smooth or 2 stairs. kind 5 lift 4x4 with side 0 west 1 east 2 north 3 south, kind 6 glass deck spans 2 levels, kind 7 open sky. No props in spanning rooms. solids in ordinary rooms have points as simple room-local [x,z] polygon coordinates in metres with 0.05m precision, base and cm in centimetres above floor, cm 0 to ceiling, slope 0 flat or 1..4 ramp direction. Props are [column,row,model,quarterTurns], -2 start, -3 guard, -4 objective, -5 hunter, -6 guaranteed guard, -7 nav, -8 checkpoint, -9 extraction. Walls and openings must permit routes between all rooms. Light fixtures [x,z,"#rrggbb",percent,radiusCm]. Paint slots floor, ceiling, west,east,north,south use null or {id:1..160,scale:25..400,turn:0..3,u:0,v:0}.`
module.exports=async function proposal(project,note,send=fetch){
 const key=process.env.OPENAI_API_KEY
 if(!key)throw Error('No OPENAI_API_KEY set. Prepare request still works with your current chat.')
 if(!note?.text?.trim()||note.text.length>5000)throw Error('Enter a request of 1 to 5000 characters')
 const response=await send('https://api.openai.com/v1/responses',{
  method:'POST',redirect:'error',signal:AbortSignal.timeout(150000),
  headers:{Authorization:'Bearer '+key,'Content-Type':'application/json'},
  body:JSON.stringify({model:process.env.STUDIO_MODEL||'gpt-4.1',store:false,instructions:guide,input:JSON.stringify({project,note}),text:{format:{type:'json_object'}}})
 })
 if(!response.ok)throw Error('OpenAI API returned '+response.status+'. Check your model and API access.')
 const result=await response.json()
 const raw=result.output.flatMap(o=>o.content||[]).find(c=>c.type==='output_text')?.text
 if(!raw||raw.length>450000)throw Error('The response did not contain a usable project')
 const draft=JSON.parse(raw),g=layout(draft)
 if(g.errors.length)throw Error('Proposed change failed validation. '+g.errors[0])
 return draft
}
