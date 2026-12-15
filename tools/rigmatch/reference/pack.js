// UTF-8 STORE archive, no dependencies. The bank contains at most nine small presets.
function makeZip(files) {
  function crc(bytes) {
    let c = -1
    for (const byte of bytes) {
      c ^= byte
      for (let i=0;i<8;i++) c = (c >>> 1) ^ ((c & 1) ? 0xedb88320 : 0)
    }
    return (~c) >>> 0
  }
  const encoder = new TextEncoder()
  const u16 = n => new Uint8Array([n,n>>>8])
  const u32 = n => new Uint8Array([n,n>>>8,n>>>16,n>>>24])
  const body=[], index=[]
  let offset=0, size=0
  for (const [file,bytes] of files) {
    const name=encoder.encode(file)
    const header=[u16(20),u16(2048),u16(0),u16(0),u16(33),u32(crc(bytes)),u32(bytes.length),u32(bytes.length),u16(name.length),u16(0)]
    body.push(u32(0x04034b50),...header,name,bytes)
    index.push(u32(0x02014b50),u16(20),...header,u16(0),u16(0),u16(0),u32(0),u32(offset),name)
    offset+=30+name.length+bytes.length
    size+=46+name.length
  }
  return new Blob([...body,...index,u32(0x06054b50),u32(0),u16(files.length),u16(files.length),u32(size),u32(offset),u16(0)],{type:'application/zip'})
}
if (typeof module !== 'undefined') module.exports = makeZip
