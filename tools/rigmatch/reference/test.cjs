const assert = require('node:assert/strict')
const test = require('node:test')
const bank = require('./bank.json')
const B = require('./bank.js')
const zip = require('./pack.js')
const fs = require('node:fs')
const path = require('node:path')

test('R1 has the expected two stock-compatible presets and excludes stacked cabs',()=>{
  assert.equal(bank.rigs.length,9)
  assert.equal(new Set(bank.rigs.map(r=>r.name)).size,9)
  assert.deepEqual(bank.rigs.filter(r=>!r.model&&!r.cab).map(r=>r.id),['solo','edge'])
  for (const rig of bank.rigs.filter(r=>r.model))
    assert.equal(!rig.cab,bank.assets[rig.model].kind==='full-rig')
  assert.throws(()=>B.build(bank,{model:'full',cab:.65},{full:'{}'},0))
  assert.throws(()=>B.build(bank,bank.rigs[0],{},25))
  assert.throws(()=>B.build(bank,bank.rigs[1],{},0))
})

test('asset identity and JUCE encoding',async()=>{
  for (const ref of Object.values(bank.assets)){
    assert.match(ref.sha256,/^[a-f0-9]{64}$/)
    assert.match(ref.url,/^https:\/\/(raw|media)\.githubusercontent\.com\//)
    await assert.rejects(B.check(ref,new Uint8Array([0])))
  }
  assert.equal(B.binary(new Uint8Array([255,0,0])),'3.+C..')
})

test('local .strata header and ZIP signatures',async()=>{
  const files=[]
  for(const rig of bank.rigs.filter(r=>!r.cab&&!r.model)){
    const bytes=B.build(bank,rig,{},0)
    assert.equal(new DataView(bytes.buffer).getUint32(4,true),bytes.length-9)
    assert.equal(Buffer.from(bytes.slice(0,4)).toString(),'VC2!')
    assert.equal(bytes.at(-1),0)
    assert.equal(Buffer.from(bytes).toString().match(/<PARAM id=/g).length,118)
    files.push([rig.name+'.strata',bytes])
  }
  const bytes=Buffer.from(await zip(files).arrayBuffer())
  assert.equal(bytes.readUInt32LE(0),0x04034b50)
  assert.equal(bytes.readUInt32LE(bytes.length-22),0x06054b50)
  assert.equal(bytes.readUInt16LE(bytes.length-12),2)
})

test('optional unmodified downloads', {skip:!process.env.STRATA_R1_DIR},async()=>{
  const data={}
  for(const [id,ref] of Object.entries(bank.assets)){
    const file=ref.kind==='ir'?'v30-'+id+'.wav':id+'.nam'
    data[id]=await B.check(ref,fs.readFileSync(path.join(process.env.STRATA_R1_DIR,file)))
  }
  for(const rig of bank.rigs){
    const xml=Buffer.from(B.build(bank,rig,data,0)).toString()
    assert.equal((xml.match(/<Slot index=/g)||[]).length,rig.cab?2:0)
    assert.equal(xml.includes(' json="'),!!rig.model)
    if(rig.id==='full')assert.match(xml,/id="cab_on" value="0"/)
  }
})
