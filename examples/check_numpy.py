"""Offline analysis tests. With --timing, benchmark a synthetic 4M record per channel.
Exercises the client entirely in memory, without network access or file output.
"""
import argparse,hashlib,json,statistics,struct,time
from pathlib import Path
import numpy as np
from numpy_wave import PAGE,GROUP,read_pages,from_bytes
from export_wave import rows,decode

class Feed:
    def __init__(self,raw,fault=""):
        self.raw=raw
        self.calls=0
        self.fault=fault
    def record(self,*,on_page):
        self.calls+=1
        total=len(self.raw)
        for off in range(0,total,PAGE):
            part=self.raw[off:off+PAGE]
            if self.fault=="drop" and off:break
            if self.fault=="bad_size" and off:part=part[:-1]
            if self.fault=="break" and off:raise ValueError("link interrupted")
            on_page(off,total+(1 if self.fault=="new_total" and off else 0),part)
            if self.fault=="twice":on_page(off,total,part)
        if self.fault=="flip":return self.raw[:-1]+bytes([self.raw[-1]^1])
        return self.raw

def generated(mask,groups):
    size=GROUP*groups*mask.count(b"1")
    h=bytearray(128)
    h[:29]=b"#9%09d%09d%09d"%(min(8128,size+128),size,0)
    h[75:79]=mask
    h[79:88]=b"250000000"
    h[47:54]=b"0.50000"
    h[54:61]=b"2.00000"
    struct.pack_into("<hh",h,39,317,-222)
    data=np.arange(size,dtype=np.int32)
    a=(data*7+(data//2000)*13-109).astype(np.int8)
    return bytes(h)+a.tobytes()

def check(raw):
    a=from_bytes(raw)
    assert not a.provisional and not a.first
    assert not a.blocks.flags.writeable
    assert np.shares_memory(a.blocks,np.frombuffer(raw,dtype=np.int8))
    feed=Feed(raw); chunks=[]
    b=read_pages(feed,chunks.append)
    assert np.array_equal(a.blocks,b.blocks) and feed.calls==1
    n=0
    for r in chunks:
        assert r.provisional and r.first==n and r.channels==a.channels and not r.blocks.flags.writeable
        assert r.seconds()[0]==n/a.rate
        n+=r.count
    assert n==a.count
    assert chunks[0].count==(min(PAGE,len(raw))-128)//(GROUP*len(a.channels))*GROUP
    meta=decode(raw)
    expected=np.frombuffer(raw,dtype=np.int8,offset=128)
    table=rows(raw,meta)
    next(table)
    short=np.array([next(table) for _ in range(min(2010,a.count))],dtype=float)
    for idx,ch in enumerate(a.channels):
        flat=a.codes(ch).reshape(-1)
        assert np.shares_memory(a.codes(ch),a.blocks)
        assert np.array_equal(np.concatenate([v.codes(ch) for v in chunks]).reshape(-1),flat)
        assert np.array_equal(expected.reshape(-1,len(a.channels)*GROUP)[:,idx*GROUP:(idx+1)*GROUP].reshape(-1),flat)
        volts=a.volts(ch)
        assert volts.size==a.count and np.isfinite(volts).all()
        assert np.allclose(volts,np.concatenate([v.volts(ch) for v in chunks]),rtol=1e-14,atol=1e-14)
        assert np.allclose(short[:,2*idx+2],volts[:len(short)],rtol=1e-9,atol=1e-10)
        assert np.array_equal(short[:,2*idx+1],flat[:len(short)])
        assert np.allclose(short[:,0],np.arange(len(short))/a.rate,rtol=1e-11,atol=1e-14)
    return dict(channels=a.channels,count=a.count,previews=len(chunks),first=chunks[0].count)

def errors():
    raw=generated(b"1100",201)
    assert len(raw)>PAGE
    for mode in ("drop","twice","new_total","flip","bad_size","break","bad_mask","bad_header","consumer"):
        data=raw
        if mode=="bad_mask":data=raw[:75]+b"1010"+raw[79:]
        if mode=="bad_header":data=b"!"+raw[1:]
        src=Feed(data,mode)
        def report(r):
            if mode=="consumer":raise ValueError("analysis aborted")
        try:read_pages(src,report)
        except ValueError:pass
        else:raise AssertionError(mode)
        assert src.calls==1
    for d in (raw[:-1],raw+b"0",bytearray(raw),b"#9",b""):
        try:from_bytes(d)
        except (TypeError,ValueError):pass
        else:raise AssertionError("partial/mutable")


def wire_test(raw):
    """Run Scope.record with only HTTP replaced. Never expose a bad page to analysis."""
    import sys,zlib
    from urllib.parse import parse_qs
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"pc"))
    from scopeair import Scope,LOOPBACK,InstrumentError

    class Transport(Scope):
        def __init__(self,fault=""):
            super().__init__(host=LOOPBACK)
            self.page=0
            self.fault=fault

        def _request(self,path,body=None,headers=None):
            if path=="/control" and body is None:
                state=dict(enabled=1,ticket=88,frame=10,pending=0,session=7,ack=42+self.page,result=1)
                return 200,json.dumps(state).encode(),0
            if path=="/control":
                self.page+=1
                assert headers['X-Scope-Ticket']=="88"
                assert parse_qs(body.decode('ascii'))==dict(session=["7"],frame=["10"],setting=["4"],choice=[str(self.page)])
                return 202,json.dumps(dict(id=42+self.page)).encode(),0
            assert path=="/record" and body is None and self.page>0
            offset=PAGE*(self.page-1)
            part=raw[offset:offset+PAGE]
            n=len(raw)
            first_id=44 if self.page==2 and self.fault=="capture" else 43
            pkt=bytearray(512)+part
            struct.pack_into("<8sHHHH12I",pkt,0,b"SCOPEAIR",1,4,0,0,10+self.page,len(part),
                             n,offset,first_id,7,42+self.page,1,4,self.page,n,0)
            struct.pack_into("<I",pkt,60,zlib.crc32(part,zlib.crc32(pkt[:60])))
            if self.page==2 and self.fault=="crc":pkt[-1]^=1
            return 200,bytes(pkt),0

    device=Transport()
    starts=[]
    record=read_pages(device,lambda group:starts.append(group.first))
    assert len(raw)>PAGE and starts[0]==0 and len(starts)>1
    assert device.page==(len(raw)+PAGE-1)//PAGE==device.last['pages']
    assert np.array_equal(record.blocks,from_bytes(raw).blocks)
    for fault in ("crc","capture"):
        bad=Transport(fault)
        starts=[]
        try:read_pages(bad,lambda group:starts.append(group.first))
        except InstrumentError as error:
            assert str(error)=={"crc":"CRC mismatch","capture":"record identity mismatch"}[fault]
        else:raise AssertionError(fault)
        assert starts==[0] and bad.page==2
    return dict(pages=device.page,bad_crc_rejected=True,bad_capture_rejected=True)

def timing(raw):
    v=from_bytes(raw)
    def bench(fn,n):
        fn()
        xs=[]
        for i in range(n):
            t=time.perf_counter_ns()
            a=fn()
            xs.append((time.perf_counter_ns()-t)/1e6)
            del a
        return round(statistics.median(xs),6)
    # In-memory only. No file I/O, QEMU execution, or wireless latency included.
    return dict(view_ms=bench(lambda:from_bytes(raw),101),
                two_voltage_arrays_ms=bench(lambda:(v.volts(1),v.volts(2)),9),
                preview_and_compare_ms=bench(lambda:read_pages(Feed(raw),lambda d:None),9))

def main():
    if not __debug__:raise RuntimeError("Assertions must be enabled")
    ap=argparse.ArgumentParser()
    ap.add_argument("--timing", action="store_true", help="time in-memory analysis on synthetic data")
    args=ap.parse_args()
    tests=0
    for mask in (b"1000",b"0100",b"1100"):
        for groups in (1,2,20,131,132,262,263,501):
            obj=check(generated(mask,groups))
            assert obj["channels"]==tuple(i+1 for i,x in enumerate(mask) if x==49)
            tests+=1
    check(generated(b"1000",4000));tests+=1
    errors()
    result={"synthetic_passed":tests,"fault_cases_passed":14,"numpy":np.__version__,
            "scope_or_wifi_timing":False,"analysis_sha256":hashlib.sha256((Path(__file__).parent/"numpy_wave.py").read_bytes()).hexdigest()}
    if args.timing:
        raw=generated(b"1100",2000)
        result["dual_4M"]=check(raw)
        assert result["dual_4M"]==dict(channels=(1,2),count=4000000,previews=16,first=262000)
        result["pc_in_memory_only"]=timing(raw)
    result["simulated_transport"]=wire_test(raw if args.timing else generated(b"1100",263))
    print(json.dumps(result,indent=2))
if __name__=="__main__":main()
