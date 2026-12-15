"""DSO2D15 display traces, distinct from a full native acquisition.

ScopeAir 0.7 / phoenix 250418. The LCD trace packets have their own framing,
not the :DATA:ALL? header. The ADC clock is NOT the display-point time axis.
Only the observed 3850-point CH1, CH2 and dual layouts are accepted.
"""
from __future__ import annotations
import csv, hashlib, json, math, re, time
from dataclasses import dataclass
from pathlib import Path
from scopeair import InstrumentError

COMMAND=':WAVeform:DATA:DISP?'
N=3850
def number(b):
    if not b.isdigit():raise InstrumentError('malformed display packet number')
    return int(b)
def positive(b):
    if not re.fullmatch(rb'[+]?\d+(?:\.\d*)?(?:[Ee][+-]?\d+)?',b):raise InstrumentError('invalid display scale or rate')
    v=float(b)
    if not (math.isfinite(v) and v>0):raise InstrumentError('invalid display scale or rate')
    return v
def header(a):
    if len(a)!=128 or a[:11]!=b'#9000000128' or a[11:12] not in (b'0',b'1') or not a[12:13].isdigit() or number(a[22:31])!=0:
        raise InstrumentError('unrecognized display trace header')
    if a[75:79] not in (b'1000',b'0100',b'1100'):raise InstrumentError('unsupported display channels')
    channels={}
    for i in (0,1):
        if a[75+i]!=49:continue
        b=a[31+4*i:35+4*i]
        if not re.fullmatch(rb'[+-]?\d{3,4}',b):raise InstrumentError('invalid display offset')
        channels['CH'+str(i+1)]=dict(offset_counts=int(b),volts_per_div=positive(a[47+7*i:54+7*i]))
    if number(a[13:22])!=99+len(channels)*N:raise InstrumentError('unexpected display trace layout')
    return dict(channels=channels,points_per_channel=N,acquisition_rate_Hz=positive(a[79:88]),
                running=a[11]==49,trigger_code=int(a[12:13]),source='DSO2D15 display points',
                continuous=False,raw_acquisition=False)
@dataclass
class Trace:
    packets:tuple[bytes,...]
    info:dict
    def codes(self):
        return {name:memoryview(pkt)[29:].cast('b') for name,pkt in zip(self.info['channels'],self.packets[1:])}
    def rows(self):
        columns=self.info['channels'];codes=self.codes();dt=self.info.get('display_step_s_estimate')
        yield ['index']+(['estimated_s_from_first_point'] if dt else [])+[v for k in columns for v in (k+'_code',k+'_V')]
        for i in range(N):
            row=[i]+([format(i*dt,'.14g')] if dt else [])
            for k,desc in columns.items():
                v=codes[k][i]
                row.extend((v,format((v-desc['offset_counts'])*desc['volts_per_div']/25,'.10g')))
            yield row
    def save(self,dest):
        dest=Path(dest)
        if dest.resolve()!=dest.absolute() or not dest.is_dir() or any(dest.iterdir()):
            raise ValueError('empty output directory without path redirection required')
        wire=b''.join(self.packets)
        with (dest/'display-packets.bin').open('xb') as fp:fp.write(wire)
        with (dest/'trace.csv').open('x',encoding='ascii',newline='') as fp:csv.writer(fp).writerows(self.rows())
        info=dict(self.info,packet_sizes=list(map(len,self.packets)),sha256=hashlib.sha256(wire).hexdigest())
        with (dest/'trace.json').open('x',encoding='utf8') as fp:json.dump(info,fp,indent=2,allow_nan=False)
def parse(packets):
    if not packets:raise InstrumentError('no display trace')
    info=header(packets[0])
    if len(packets)!=1+len(info['channels']):raise InstrumentError('incomplete display trace')
    total=number(packets[0][13:22])
    for i,p in enumerate(packets[1:]):
        if (len(p)!=N+29 or p[:2]!=b'#9' or number(p[2:11])!=len(p) or
                number(p[11:20])!=total or number(p[20:29])!=99+i*N):
            raise InstrumentError('mixed or truncated display trace')
    return Trace(tuple(packets),info)
def timing(c):
    mode,zoom,scale=c.batch(':TIM:MODE?',':TIM:WIND:ENAB?',':TIM:SCAL?')
    if mode.upper().strip() not in (b'MAIN',b'NORM',b'NORMAL',b'YT',b'Y-T') or zoom.upper().strip() not in (b'0',b'OFF'):
        raise InstrumentError('estimated timing requires normal timebase, zoom off')
    return positive(scale.strip())
def get_trace(c,*,timed=False):
    # Caller holds the Scope lock. Never make an acquisition setting change.
    start=time.perf_counter()
    packets=[];sid=prev=None;spent=0;drained=0;empty=0
    scale=timing(c) if timed else None
    if timed:sid=c.last['session'];prev=c.last['id']
    for i in range(36):
        if time.perf_counter()-start>16:break
        raw=c.query_bytes(COMMAND)
        if sid is not None and (sid!=c.last['session'] or c.last['id']<=prev):
            raise InstrumentError('instrument changed during display point read')
        sid=c.last['session'];prev=c.last['id'];spent+=c.last['scope_ms']
        if not packets:
            if raw==b'#9000000000':
                empty+=1;time.sleep(.025);continue
            if len(raw)==N+29 and raw[:11]==b'#9000003879' and drained<2:
                # Finish an old response without publishing its tail.
                drained+=1;continue
            info=header(raw)
        packets.append(raw)
        if len(packets)==len(info['channels'])+1:
            t=parse(packets)
            if timed:
                if timing(c)!=scale or c.last['session']!=sid or c.last['id']<=prev:
                    raise InstrumentError('timebase or session changed')
                t.info.update(time_per_div_s=scale,display_step_s_estimate=scale/250.0,
                              time_basis='Approximate, 250 display points per division in QEMU, relative to first display point')
            t.info.update(elapsed_ms=round((time.perf_counter()-start)*1000,3),trace_commands=i+1,
                          trace_scope_ms=spent,empty_replies=empty,discarded_old_packets=drained)
            return t
    raise InstrumentError('no complete display trace available. No settings were changed.')
