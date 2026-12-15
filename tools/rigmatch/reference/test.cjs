const assert = require('node:assert/strict')
const test = require('node:test')
const bank = require('./bank.json')
const B = require('./bank.js')
const zip = require('./pack.js')
const fs = require('node:fs')
const path = require('node:path')

test('R1.1 has three stock-compatible presets and excludes stacked cabs',()=>{
  assert.equal(bank.rigs.length,11)
  assert.equal(new Set(bank.rigs.map(r=>r.name)).size,11)
  assert.deepEqual(bank.rigs.filter(r=>!r.model&&!r.cab).map(r=>r.id),['solo','edge','tightcore'])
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
  assert.equal(bytes.readUInt16LE(bytes.length-12),3)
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

test('head trial holds the external chain constant and excludes Full Rig and stock cabs',()=>{
  assert.deepEqual(bank.comparison,['dual','rift','tight','red','peavey','mark','bad'])
  const byId=id=>bank.rigs.find(r=>r.id===id)
  const fixed=p=>Object.fromEntries(Object.entries(p).filter(([id])=>!id.startsWith('amp_')))
  const common=fixed(B.parameters(bank,byId('tight'),-8,'heads'))
  for (const id of bank.comparison) {
    const rig=byId(id), p=B.parameters(bank,rig,-8,'heads')
    assert.deepEqual(fixed(p),common)
    assert.equal(rig.cab,.65)
    assert.deepEqual([p.input,p.output,p.eq_on,p.pedal_on,p.amp_damping,p.amp_impact],[-8,-6,0,1,0,0])
    assert.equal(p.amp_on,1)
    assert.equal(p.amp_gain,rig.model?50+(13-bank.assets[rig.model].dbu)/.4:B.parameters(bank,rig,-8).amp_gain)
  }
  for(const id of ['full','edge','solo','tightcore'])
    assert.throws(()=>B.parameters(bank,byId(id),0,'heads'))
  assert.throws(()=>B.parameters(bank,byId('tight'),0,'typo'))
  assert.throws(()=>B.parameters(bank,byId('tight'),NaN))
})

test('R1.1 keeps both original voicings available, with independent gates and boost levels',()=>{
  for(const id of ['solo','rift','tightcore','tight']){
    const r=bank.rigs.find(r=>r.id===id)
    const p=B.parameters(bank,r,0)
    assert.deepEqual([p.gate_threshold,p.gate_release,p.pedal_level,p.amp_gain,p.di_touch],
      id.startsWith('tight')?[-54,18,.5,29,60]:[-65,38,2,32,58])
  }
})
