#!/usr/bin/env python3
"""Encode generated frame artwork as uncompressed SNES .sgb data.

This is the asset build step: normalize the frame's empty viewport, resample
its surrounding strips to GBA size, quantize to 15 colors, and encode tiles.
It does not generate artwork. Source PNGs are preserved alongside the output.
"""
from pathlib import Path
import argparse,struct
from PIL import Image

def black_span(values,center):
    lo=hi=center
    assert max(values[center])<16,'Expected a plain black game window'
    while lo>0 and max(values[lo-1])<16:lo-=1
    while hi+1<len(values) and max(values[hi+1])<16:hi+=1
    return lo,hi+1

def encode(source,output,quantizer="median"):
    im=Image.open(source).convert('RGB');w,h=im.size
    left,right=black_span([im.getpixel((x,h//2)) for x in range(w)],w//2)
    top,bottom=black_span([im.getpixel((w//2,y)) for y in range(h)],h//2)
    assert 0<left<right<w and 0<top<bottom<h
    frame=Image.new('RGB',(240,160))
    xs=[0,left,right,w];ys=[0,top,bottom,h];dx=[0,40,200,240];dy=[0,8,152,160]
    for y in range(3):
        for x in range(3):
            if x==y==1:continue
            part=im.crop((xs[x],ys[y],xs[x+1],ys[y+1])).resize((dx[x+1]-dx[x],dy[y+1]-dy[y]),Image.Resampling.NEAREST)
            frame.paste(part,(dx[x],dy[y]))
    coords=[(x,y) for y in range(160) for x in range(240) if not(40<=x<200 and 8<=y<152)]
    samples=Image.new('RGB',(len(coords),1));samples.putdata([frame.getpixel(p) for p in coords])
    method=Image.Quantize.MAXCOVERAGE if quantizer=="coverage" else Image.Quantize.MEDIANCUT
    indexed=samples.quantize(colors=15,method=method,dither=Image.Dither.NONE)
    raw=bytearray(256*224)
    for (x,y),idx in zip(coords,indexed.tobytes()):raw[(y+32)*256+x+8]=idx+1
    palette=[0]
    colors=indexed.getpalette()
    for i in range(15):
        rr,gg,bb=colors[i*3:i*3+3];palette.append((rr>>3)|((gg>>3)<<5)|((bb>>3)<<10))
    tiles=[bytes(32)];ids={tiles[0]:0};tilemap=[]
    for ty in range(28):
        for tx in range(32):
            tile=bytearray(32)
            for y in range(8):
                for x in range(8):
                    v=raw[(ty*8+y)*256+tx*8+x]
                    for p in range(4):tile[(p//2)*16+y*2+p%2]|=((v>>p)&1)<<(7-x)
            tile=bytes(tile)
            if tile not in ids:ids[tile]=len(tiles);tiles.append(tile)
            tilemap.append(ids[tile]|(4<<10))
    assert len(tiles)<=256,len(tiles)
    blob=b''.join(tiles)+bytes((256-len(tiles))*32)+struct.pack('<896H',*tilemap)+struct.pack('<64H',*(palette+[0]*48))
    assert len(blob)==10112
    output.write_bytes(blob)
    # Exact hardware-color preview, decoded from the indexed build input.
    preview=Image.new('RGB',(256,224))
    rgb=[((v&31)*255//31,((v>>5)&31)*255//31,((v>>10)&31)*255//31) for v in palette]
    preview.putdata([rgb[v] for v in raw]);preview.crop((8,32,248,192)).save(output.with_suffix('.preview.png'))
    print(output.name,len(tiles),'unique tiles, 15 colors')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('source',type=Path);p.add_argument('output',type=Path);p.add_argument('--quantizer',choices=('median','coverage'),default='median');a=p.parse_args();encode(a.source,a.output,a.quantizer)
