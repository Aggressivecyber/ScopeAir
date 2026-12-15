"""Optional analysis example. Importing it opens no instrument or file on the bench.
A complete raw record yields read-only NumPy block views without copying samples.
During a long capture only fully paired groups are emitted. Keep them provisional
until read_pages() returns successfully. No retries and no settings changes.
"""
from __future__ import annotations
from dataclasses import dataclass
from pathlib import Path
import struct,sys

import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from export_wave import decode,positive

GROUP=2000
PAGE=524288

@dataclass(frozen=True)
class Samples:
    """One or more groups, in time order. Index zero is the record start."""
    blocks: np.ndarray               # (groups, enabled channels, 2000), int8
    channels: tuple[int,...]
    offsets: tuple[int,...]
    scales: tuple[float,...]
    rate: float
    first: int
    provisional: bool

    @property
    def count(self):
        return self.blocks.shape[0]*GROUP

    def codes(self,ch):
        """Read-only (groups, 2000) view. A single flat array may require copying."""
        return self.blocks[:,self.channels.index(ch),:]

    def volts(self,ch):
        """Flat voltage array. Cast before subtracting to prevent int8 wraparound."""
        i=self.channels.index(ch)
        out=np.subtract(self.blocks[:,i,:],float(self.offsets[i]),dtype=np.float64,order="C")
        out*=self.scales[i]/25.0
        return out.reshape(-1)

    def seconds(self):
        """Time since the first sample of the record, not a trigger timestamp."""
        return np.arange(self.first,self.first+self.count,dtype=np.float64)/self.rate

def _view(data,params,first,temporary):
    channels,offsets,scales,rate=params
    a=np.frombuffer(data,dtype=np.int8).reshape(-1,len(channels),GROUP)
    return Samples(a,channels,offsets,scales,rate,first,temporary)

def from_bytes(raw):
    """Decode a complete scope.capture() or scope.record() reply, never a display trace."""
    if type(raw) is not bytes:raise TypeError("immutable record bytes required")
    meta=decode(raw)
    if int(raw[2:11])<=128:raise ValueError("empty initial data packet")
    entries=meta["channels"]
    params=tuple(tuple(item[key] for item in entries)
                 for key in ("channel","offset_counts","volts_per_div"))+(meta["sample_rate_Hz"],)
    return _view(memoryview(raw)[128:],params,0,False)

def _head(first,total):
    if (len(first)<128 or first[:2]!=b"#9" or not first[2:29].isdigit()
        or not 128<int(first[2:11])<=total or int(first[11:20])!=total-128
        or int(first[20:29])!=0 or first[75:79] not in (b"1000",b"0100",b"1100")):
        raise ValueError("bad first page")
    channels=tuple(n for n in (1,2) if first[74+n]==49)
    if (total-128)%(len(channels)*GROUP):raise ValueError("incomplete channel pairs")
    offsets=tuple(struct.unpack_from("<h",first,39+(n-1)*2)[0] for n in channels)
    scales=tuple(positive(first[47+(n-1)*7:54+(n-1)*7]) for n in channels)
    return channels,offsets,scales,positive(first[79:88])

def read_pages(scope,consume):
    """Make exactly one record request. consume(Samples) is called inline, keep it quick.
    Each call gets just the new, provisional samples. A failed read never returns
    a finished record. Never send instrument commands from inside consume().
    """
    if not callable(consume):raise TypeError("consume must be callable")
    expected=received=emitted=0
    tail=b""
    params=None
    parts=[]
    def on_page(offset,total,chunk):
        nonlocal expected,received,emitted,params,tail
        if (type(chunk) is not bytes or not 2128<=total<=8000128 or not 0<=offset<total
            or offset!=received or len(chunk)!=min(PAGE,total-offset) or (offset and total!=expected)):
            raise ValueError("incomplete, duplicated, or reordered page")
        parts.append(chunk)
        if offset==0:
            expected=total
            params=_head(chunk,total)
        data=memoryview(chunk)[0 if offset else 128:]
        if tail:data=memoryview(b"".join((tail,data)))
        size=len(params[0])*GROUP
        usable=len(data)//size*size
        tail=bytes(data[usable:])
        received+=len(chunk)
        if usable:
            group=_view(data[:usable],params,emitted,True)
            consume(group)
            emitted+=group.count
    raw=scope.record(on_page=on_page)
    if not expected or received!=expected or len(raw)!=expected or tail:
        raise ValueError("unfinished record")
    if type(raw) is not bytes or any(not raw.startswith(page,i*PAGE) for i,page in enumerate(parts)):
        raise ValueError("record differs from delivered pages")
    final=from_bytes(raw)
    if final.count!=emitted or params!=(final.channels,final.offsets,final.scales,final.rate):
        raise ValueError("record metadata changed")
    return final
