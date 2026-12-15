"""Check the separate, fixed-size LCD trace protocol and boundary cases."""
import json,csv,tempfile,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'pc'))
(ROOT/'temp').mkdir(exist_ok=True)
from scopeair import InstrumentError,Scope
from display_trace import parse,COMMAND
def packets(mask=b'1100'):
    total=99+3850*mask.count(b'1')
    h=bytearray(128)
    h[:31]=b'#900000012811%09d000000000'%total
    h[31:47]=b'0012-01200000000'
    h[47:61]=b'5.0e-011.0e+00'
    h[75:79]=mask;h[79:88]=b'1.250e+08'
    parts=[bytes(h)]
    for i,k in enumerate(k for k,v in enumerate(mask[:2]) if v==49):
        data=bytes([193,87] if k==0 else [244,38])*1925
        parts.append((b'#9000003879%09d%09d'%(total,99+i*3850))+data)
    return parts
class Mock(Scope):
    def __init__(self,r,swap=False,zoom=b'OFF'):
        super().__init__('127.0.0.1')
        self.pending=iter(r);self.i=0;self.swap=swap;self.zoom=zoom
    def _request(self,*a,**kw):raise AssertionError('unexpected HTTP access')
    def batch(self,*commands):
        self.i+=1
        self.last=dict(id=self.i,session=2 if self.i==2 and self.swap else 1,scope_ms=10)
        if commands==(':TIM:MODE?',':TIM:WIND:ENAB?',':TIM:SCAL?'):return [b'MAIN',self.zoom,b'2.0e-4']
        assert commands==(COMMAND,)
        return [next(self.pending)]
def reject(fn):
    try:fn()
    except InstrumentError:return
    raise AssertionError('bad preview accepted')
for mask in (b'1000',b'0100',b'1100'):
    data=packets(mask)
    out=Mock([b'#9000000000',data[-1],*data]).trace(timed=True)
    assert out.info['points_per_channel']==3850 and out.info['empty_replies']==1 and out.info['discarded_old_packets']==1
    assert out.info['display_step_s_estimate']==.0002/250 and out.info['acquisition_rate_Hz']==125000000
    rows=list(out.rows())
    assert len(rows)==3851 and float(rows[2][1])==8e-7
    if mask[0]==49:assert [float(x[3]) for x in rows[1:3]]==[-1.5,1.5]
    if mask[1]==49:assert [float(x[-1]) for x in rows[1:3]]==[0,2]
    with tempfile.TemporaryDirectory(dir=ROOT/'temp') as d:
        base=Path(d);out.save(base)
        assert (base/'display-packets.bin').read_bytes()==b''.join(data)
        assert json.loads((base/'trace.json').read_text())['raw_acquisition'] is False
        assert len(list(csv.reader((base/'trace.csv').read_text().splitlines())))==3851
    reject(lambda:parse(data[:-1]))
    reject(lambda:parse(data[:-1]+[data[-1][:-1]]))
    reject(lambda:Mock(data,True).trace())
    reject(lambda:Mock(data,zoom=b'ON').trace(timed=True))
a,b,c=data
reject(lambda:parse([a,c,b]))
reject(lambda:parse([a,b,b]))
reject(lambda:parse([a[:20]+b'X'+a[21:],b,c]))
reject(lambda:parse([a[:75]+b'1111'+a[79:],b,c]))
reject(lambda:parse([a,b[:11]+b'000003949'+b[20:],c]))
reject(lambda:Mock([a,b,b'#9000000000']).trace())
reject(lambda:Mock([b'#9000000000']*36).trace())
assert 'display_step_s_estimate' not in Mock(data).trace().info
print('PASS: CH1/CH2/dual display formats, scales, signed offsets, timing distinct from ADC rate, packet/session mismatch and missing data')
