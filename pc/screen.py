"""ScopeAir RGB565 display frame decoder. Standard library only."""
from __future__ import annotations
import struct,zlib
from scopeair import parse_wire,InstrumentError
W,H=800,480
def rgb565(packet):
    h,p=parse_wire(packet)
    if (h['width'],h['height'])!=(W,H):raise InstrumentError('screen geometry')
    if h['kind']==1 and len(p)==W*H*2:return bytes(p)
    if h['kind']==6:
        out=bytearray()
        i=0
        while i<len(p):
            tag=p[i];i+=1
            if tag in (127,255):
                if i+2>len(p):raise InstrumentError('truncated run')
                n=p[i]|p[i+1]<<8;i+=2
            else:n=tag+1 if tag<64 else tag-61 if tag<127 else tag-127
            if not n or len(out)+n*2>W*H*2:raise InstrumentError('bad run length')
            if tag>=128:
                if len(out)<2*W:raise InstrumentError('bad row reference')
                out.extend((out[-W*2:]*((n+W-1)//W))[:n*2])
            elif tag>=64:
                if i+2>len(p):raise InstrumentError('partial colour')
                out.extend(bytes(p[i:i+2])*n);i+=2
            else:
                if i+2*n>len(p):raise InstrumentError('short literal data')
                out.extend(p[i:i+2*n]);i+=2*n
        if len(out)!=W*H*2:raise InstrumentError('truncated LCD')
        return bytes(out)
    if h['kind']!=2:raise InstrumentError('not a screen')
    out=bytearray()
    i=0
    while i<len(p):
        item=p[i];i+=1
        count=1+(item&127);size=2 if item&128 else 2*count
        if i+size>len(p) or len(out)+count*2>W*H*2:raise InstrumentError('invalid pixel run')
        if item&128:out.extend(bytes(p[i:i+size])*count)
        else:out.extend(p[i:i+size])
        i+=size
    if len(out)!=W*H*2:raise InstrumentError('truncated screen')
    return bytes(out)
def png(packet,swap=False):
    """Convert an unmodified, CRC-checked screen frame to a lossless truecolour PNG."""
    table=[None]*65536
    for k in range(65536):
        red=(k>>11)*255//31;green=((k>>5)&63)*255//63;blue=(k&31)*255//31
        table[k]=bytes((blue,green,red) if swap else (red,green,blue))
    words=struct.unpack('<384000H',rgb565(packet))
    data=bytearray()
    for y in range(H):
        data.append(0)
        data.extend(b''.join(table[k] for k in words[y*W:(y+1)*W]))
    be=lambda v:struct.pack('>I',v)
    def chunk(kind,b):return be(len(b))+kind+b+be(zlib.crc32(kind+b))
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',be(W)+be(H)+b'\x08\x02\x00\x00\x00')+chunk(b'IDAT',zlib.compress(data,3))+chunk(b'IEND',b'')
