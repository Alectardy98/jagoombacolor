import struct

def patch_border(emulator, offset, data):
    assert len(data)==0x2780
    h=2166136261
    for b in data: h=((h^b)*16777619)&0xffffffff
    slot=struct.pack('<4I',0x4442474a,0x30313052,len(data),h)+data
    return emulator[:offset]+slot+emulator[offset+len(slot):]

def expected_vram(data):
    output=bytearray()
    for tile in range(256):
        for y in range(8):
            planes=[data[tile*32+y*2+p] for p in (0,1,16,17)]
            pixels=[sum(((plane>>(7-x))&1)<<i for i,plane in enumerate(planes)) for x in range(8)]
            output.extend(pixels[x]|(pixels[x+1]<<4) for x in range(0,8,2))
    for (entry,) in struct.iter_unpack('<H',data[0x2000:0x2700]):
        tile=entry&255;palette=((entry>>10)&3)+1;flip=(entry>>14)&3
        output.extend(struct.pack('<H',(tile+16)|(flip<<10)|(palette<<12)))
    for (color,) in struct.iter_unpack('<H',data[0x2700:]):output.extend(struct.pack('<H',color&32767))
    return output
