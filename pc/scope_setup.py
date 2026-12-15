"""Private PC-side presets. No SAVE/RECALL on the instrument, no source output or calibration.
Only the normal timebase and edge-trigger acquisition controls are covered.
"""
from __future__ import annotations
from pathlib import Path
import hashlib,hmac,json,math,re
from scopeair import InstrumentError
from verify_live import known_id
from stream import note,stamp
SCHEMA='scopeair-dso2d15-edge-v1'
LIMITS={':TIM:SCAL':(1e-10,1000.),':TRIG:EDGE:LEV':(-10000.,10000.)}
SETS={':TRIG:EDGE:SOUR':('CHANNEL1','CHANNEL2'),':TRIG:EDGE:SLOP':('RISING','FALLING'),
      ':TRIG:SWE':('AUTO','NORMAL')}
for ch in (':CHAN1',':CHAN2'):
    LIMITS.update({ch+':PROB':(.001,10000.),ch+':SCAL':(1e-6,100000.),ch+':OFFS':(-100000.,100000.)})
    SETS.update({ch+':COUP':('AC','DC','GND'),ch+':DISP':('0','1'),ch+':INV':('0','1'),ch+':BWL':('0','1')})
KEYS=tuple(LIMITS)+tuple(SETS)
FIELDS=[s+'?' for s in KEYS]
def same(key,a,b):
    return math.isclose(float(a),float(b),rel_tol=1e-6,abs_tol=1e-14) if key in LIMITS else a.upper()==b.upper()
def validate(d):
    if type(d)!=dict or set(d)!=set(KEYS):raise ValueError('设置名称与预期不符')
    for k,v in d.items():
        if type(v)!=str or not 0<len(v)<=26 or not v.isascii():raise ValueError('不支持的设置值')
        if k in LIMITS:
            lo,hi=LIMITS[k]
            if not re.fullmatch(r'[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[Ee][+-]?\d+)?',v) or not lo<=float(v)<=hi:
                raise ValueError('设置数值超出已支持范围 '+k)
        elif v.upper() not in SETS[k]:raise ValueError('当前设置组合不支持 '+k)
    if d[':CHAN'+d[':TRIG:EDGE:SOUR'][-1]+':DISP']!='1':raise ValueError('触发通道需要打开')
def sign(d):
    validate(d)
    return hashlib.sha256(json.dumps(d,ensure_ascii=True,sort_keys=True,separators=(',',':')).encode('ascii')).hexdigest()
def load(path):
    path=Path(path).absolute()
    if path.resolve()!=path or not path.is_file() or path.stat().st_size>8192:raise ValueError('请使用本机保存的预设文件')
    j=json.loads(path.read_text(encoding='utf8'))
    if not isinstance(j,dict) or j.get('schema')!=SCHEMA:raise ValueError('无法确认预设版本')
    if sign(j['settings'])!=j.get('sha256'):raise ValueError('预设已被改动')
    return j['settings']
def snapshot(d):
    return dict(utc=stamp(),schema=SCHEMA,settings=d,sha256=sign(d))
def diff(a,b):
    return {h:{'before':a[h],'wanted':b[h]} for h in KEYS if not same(h,a[h],b[h])}
def identity(c):
    ctl=c.control()
    if not ctl['enabled'] or ctl['source'] or ctl['pending']:raise InstrumentError('请使用本机 F3 普通控制模式')
    ref=known_id()
    model=c.query_bytes('*IDN?').strip(b'\r\n\0 ').split(b',')
    if len(model)!=4 or model[1].strip()!=b'DSO2D15' or not hmac.compare_digest(model[2].strip(),ref) or model[3].strip()!=b'3.0.1(250418.00)':
        raise InstrumentError('仪器与本机备份或预定版本不一致')
    if c.last['session']!=ctl['session']:raise InstrumentError('会话已改变')
    return ctl['session']
def current(c,sid):
    def query(*q):
        a=c.batch(*q)
        if c.last['session']!=sid:raise InstrumentError('会话已改变')
        return [v.strip(b' \r\n\0').decode('ascii') for v in a]
    vals=query(':TIM:MODE?',':TIM:WIND:ENAB?',':TRIG:MODE?',*FIELDS[:9])
    if [v.upper() for v in vals[:3]]!=['MAIN','OFF','EDGE']:raise InstrumentError('只支持主时基、无缩放、边沿触发')
    data=dict(zip(KEYS,vals[3:]+query(*FIELDS[9:])))
    validate(data)
    return data
def plan(a,b):
    validate(a);validate(b)
    changes=diff(a,b)
    if any(h.endswith(':PROB') for h in changes):
        raise ValueError('探头倍率不同。为避免影响换算，请先核对实体探头，预设不会自动更改倍率')
    order=[]
    for key in (':CHAN1:DISP',':CHAN2:DISP'):
        if b[key]=='1':order.append(key)
    order.extend((':TIM:SCAL',))
    for ch in (':CHAN1',':CHAN2'):
        order.extend(ch+suffix for suffix in (':COUP',':BWL',':INV',':SCAL',':OFFS'))
    order.extend((':TRIG:EDGE:SOUR',':TRIG:EDGE:SLOP',':TRIG:EDGE:LEV',':TRIG:SWE'))
    for key in (':CHAN1:DISP',':CHAN2:DISP'):
        if b[key]=='0':order.append(key)
    return [key for key in order if key in changes]
def operate(c,action,path,dest):
    if action not in ('save','compare','apply'):raise ValueError('unknown preset action')
    desired=load(path) if action!='save' else None
    sid=identity(c)
    before=current(c,sid)
    if action=='save':
        note(snapshot(before),dest/'settings.json')
        return {'saved':len(before)}
    changes=diff(before,desired)
    result={'changes':changes,'actions':[],'complete':False}
    if action=='compare':
        result['complete']=True
        note(result,dest/'difference.json');return result
    # Preserve current knobs before the first write. There is no implicit rollback:
    # after a transport failure we cannot know which settings actually took effect.
    steps=plan(before,desired)
    note(snapshot(before),dest/'before.json')
    journal=dest/'apply.json';note(result,journal)
    for header in steps:
        active=c.control()
        if not active['enabled'] or active['source'] or active['pending'] or active['session']!=sid:
            raise InstrumentError('控制已经停止或切换，未提交剩余指令')
        item={'header':header,'requested':desired[header],'confirmed':False}
        result['actions'].append(item);note(result,journal)
        value=c.write_verify(header+' '+desired[header],header+'?')
        if c.last['session']!=sid:raise InstrumentError('会话改变，设置结果未确认')
        item.update(actual=value,confirmed=same(header,desired[header],value))
        note(result,journal)
        if not item['confirmed']:raise InstrumentError('回读与目标不符，已停止 '+header)
    after=current(c,sid)
    note(snapshot(after),dest/'after.json')
    result['remaining']=diff(after,desired)
    result['complete']=not result['remaining']
    note(result,journal)
    if not result['complete']:raise InstrumentError('其他档位联动改变，请查看 apply.json')
    return result
