// Strata 0.4.5 preset encoder. Only accept the exact inputs named by the manifest.
const Bank = (() => {
  const utf8 = new TextEncoder()
  function escapeXml(value) {
    return String(value).replaceAll('&', '&amp;').replaceAll('<', '&lt;')
      .replaceAll('"', '&quot;').replaceAll('>', '&gt;').replaceAll('\n', '&#10;').replaceAll('\r', '&#13;')
  }

  // JUCE MemoryBlock::toBase64Encoding uses low bits first, with its own alphabet.
  function binary(bytes) {
    const alphabet = '.ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+'
    let result = bytes.length + '.', bits = 0, pending = 0
    for (const b of bytes) {
      pending |= b << bits
      bits += 8
      while (bits >= 6) {
        result += alphabet[pending & 63]
        pending >>>= 6
        bits -= 6
      }
    }
    return bits ? result + alphabet[pending] : result
  }

  // Both identified SMG files are mono RIFF PCM24, 96 kHz. Keep all 500 ms.
  function decodeIR(bytes) {
    const data = new DataView(bytes.buffer, bytes.byteOffset, bytes.length)
    const tag = pos => String.fromCharCode(...bytes.slice(pos, pos + 4))
    const word = pos => data.getUint16(pos, true)
    const size = pos => data.getUint32(pos, true)
    if (tag(0) !== 'RIFF' || tag(8) !== 'WAVE') throw Error('RIFF fehlt')
    let valid = false
    for (let at = 12; at + 8 <= bytes.length;) {
      const n = size(at + 4), start = at + 8
      if (start + n > bytes.length) throw Error('WAV unvollständig')
      if (tag(at) === 'fmt ' && n >= 16) {
        valid = word(start) === 1 && word(start+2) === 1 && size(start+4) === 96000 && word(start+14) === 24
      }
      if (tag(at) === 'data' && valid && n === 144003) {
        const floats = new Uint8Array(4 * n / 3), view = new DataView(floats.buffer)
        for (let i=0; i<n/3; i++) {
          const j = start + i*3
          const v = bytes[j] + 256*bytes[j+1] + 65536*data.getInt8(j+2)
          view.setFloat32(i*4, v / 8388608, true)
        }
        return binary(floats)
      }
      at = start + n + n%2
    }
    throw Error('Unerwartetes IR-Format')
  }

  async function check(ref, bytes) {
    const hashed = await crypto.subtle.digest('SHA-256', bytes)
    const digest = Array.from(new Uint8Array(hashed), b => b.toString(16).padStart(2,'0')).join('')
    if (digest !== ref.sha256) throw Error('Abweichende Datei · ' + ref.title)
    if (ref.kind === 'ir') return decodeIR(bytes)
    const raw = new TextDecoder().decode(bytes), model = JSON.parse(raw)
    if (model.metadata.gear_type !== ref.kind || model.metadata.input_level_dbu !== (ref.levelFromDescription ? undefined : ref.dbu) ||
        model.sample_rate !== 48000 || model.metadata.modeled_by !== ref.author) throw Error('NAM-Metadaten')
    return raw
  }

  // The head test shares every stage before and after the amp, including Vector.
  // Leave the internal head controls intact. The optional Full Rig stays separate.
  function parameters(bank, rig, input, mode='rig') {
    if (!['rig','heads'].includes(mode)) throw Error('Modus')
    if (mode === 'heads' && !bank.comparison.includes(rig.id)) throw Error('Kein einzelner Amp mit V30')
    if (!Number.isFinite(input) || Math.abs(input)>24) throw Error('Input außerhalb ±24 dB')
    const ref = rig.model && bank.assets[rig.model]
    const full = ref && ref.kind === 'full-rig'
    if (full && rig.cab) throw Error('Full Rig mit zweiter Box')
    if (rig.model && !ref) throw Error('Modell fehlt')
    const p = {...bank.base, ...rig.controls, input}
    if (ref) {
      // AmpSlot maps Gain to (value-50)*0.4 dB. 13 dBu is a common assumed reference,
      // not a measured interface value. Do not apply a second calibration.
      Object.assign(p, {amp_model:3,amp_gen2:0,amp_gain:50+(13-ref.dbu)/0.4,
        amp_bass:0,amp_mid:0,amp_treble:0,amp_presence:0,amp_master:0,
        amp_resonance:0,amp_damping:0,amp_impact:0,cab_on:full?0:1})
    }
    if (rig.cab) {
      const mix = rig.cab
      if (!(mix>0 && mix<=1)) throw Error('IR-Mischverhältnis')
      Object.assign(p,{cab_gen2:0,cab_model:3,cab_b_model:3,cab_b_on:mix===1?0:1,
        cab_a_level:20*Math.log10(mix),cab_b_level:mix===1?0:20*Math.log10(1-mix)})
      if (p.cab_a_level < -18 || p.cab_b_level < -18) throw Error('Pegelbereich')
    }
    if (mode === 'heads') {
      const source = bank.rigs.find(r=>r.id==='tight')
      const common = parameters(bank,source,input)
      for (const key of Object.keys(p)) {
        if (!key.startsWith('amp_')) p[key] = common[key]
      }
      Object.assign(p,{amp_damping:0,amp_impact:0,eq_on:0,output:-6})
    }
    if (Object.keys(p).length!==118 || !Object.values(p).every(Number.isFinite)) throw Error('Parameter')
    return p
  }

  function build(bank, rig, data, input, mode='rig') {
    const p = parameters(bank,rig,input,mode)
    const ref = rig.model && bank.assets[rig.model]
    const full = ref && ref.kind === 'full-rig'
    let capture = '', slots = ''
    if (ref) {
      if (!data[rig.model]) throw Error('NAM fehlt')
      capture = ' file="'+escapeXml(ref.title)+'.nam" json="'+escapeXml(data[rig.model])+'"'
    }
    if (rig.cab) {
      for (const [k,id] of ['57','440'].entries()) {
        if (!data[id]) throw Error('V30 fehlt')
        slots += '<Slot index="'+k+'" rate="96000" name="SMG_UK_V30 '+id+'_dc.wav" data="'+data[id]+'"/>'
      }
    }
    const params=Object.entries(p).map(([k,v])=>'<PARAM id="'+escapeXml(k)+'" value="'+v+'"/>').join('')
    const xml='<STRATA version="3" program="7" inputChannel="0"><PARAMETERS>'+params+
      '</PARAMETERS><Impulse name="" length="0" data="0."/><Impulses>'+slots+
      '</Impulses><Capture quality="full" cab="'+(full?2:ref?1:0)+'" calibrate="0" interfaceDbu="13"'+capture+
      '/><Midi/><Metronome bpm="120" level="-12"/></STRATA>'
    const body=utf8.encode(xml), bytes=new Uint8Array(body.length+9)
    bytes.set(utf8.encode('VC2!'))
    new DataView(bytes.buffer).setUint32(4,body.length,true)
    bytes.set(body,8)
    return bytes
  }
  return {check,build,binary,parameters}
})()
if (typeof module !== 'undefined') module.exports = Bank
