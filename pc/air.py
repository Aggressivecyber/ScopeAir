"""Console entry point. Recordings go under the project's captures directory."""
from __future__ import annotations
import argparse,datetime as dt,json,sys,time,statistics,hashlib,math
from pathlib import Path
from scopeair import Scope,InstrumentError,parse_wire
from screen import png
HERE=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(HERE/'tools'))
from export_wave import decode
def session_dir():
    root=HERE/'captures'
    if root.resolve()!=root:raise ValueError('采集目录不能重定向到其他位置')
    d=root/dt.datetime.now().astimezone().strftime('%Y%m%d_%H%M%S_%f')
    d.mkdir(parents=True,exist_ok=False)
    return d
def command_line():
    ap=argparse.ArgumentParser(description='ScopeAir · 通过现有局域网直连示波器前口开发板。')
    ap.add_argument('--host',help='指定开发板 IPv4 或配置中的 .local 名称')
    sub=ap.add_subparsers(dest='mode',required=True)
    sub.add_parser('status',help='连接状态，不向仪器发设置命令')
    sub.add_parser('read',help='读取常用档位和状态')
    p=sub.add_parser('measure',help='一次读取仪器的自动测量值，默认只读当前测量项')
    p.add_argument('--items',choices=('current','basic','all'),default='current',help='basic 和 all 会在仪器上增加测量项目')
    p=sub.add_parser('query',help='发送一条文本查询');p.add_argument('command')
    p=sub.add_parser('set',help='改一项设置并同时查询实际值');p.add_argument('command');p.add_argument('query')
    p=sub.add_parser('key',help='按一次采集键');p.add_argument('name')
    p=sub.add_parser('turn',help='旋钮左转、按下、右转');p.add_argument('knob');p.add_argument('direction',type=int,choices=(-1,0,1))
    q=sub.add_parser('preset',help='在本机保存、比较或应用边沿触发和双通道档位')
    group=q.add_subparsers(dest='operation',required=True)
    group.add_parser('save')
    for name in ('compare','apply'):group.add_parser(name).add_argument('path',type=Path)
    sub.add_parser('screen',help='保存当前仪器屏幕 PNG')
    p=sub.add_parser('trace',help='仅读取当前显示的波形点。深存储预览，不能代替原始样本')
    p.add_argument('--timed',action='store_true',help='按前后核对的主时基添加估算的相对时间，实机待验证')
    p=sub.add_parser('wave',help='保存采样记录，读取时可能短暂停采')
    g=p.add_mutually_exclusive_group()
    g.add_argument('--long',action='store_true',help='读取深存储，最长约数分钟')
    g.add_argument('--direct',action='store_true',help='通过仪器本机连接批量读取深存储，实验功能')
    p.add_argument('--progressive',action='store_true',help='配合 --long 或 --direct 使用，每页到达即在电脑上保存并校验')
    g.add_argument('--burst',type=int,choices=(2,3,4),help='一次取回多份 4 k 记录')
    p=sub.add_parser('log',help='记录测量值或短波形，不会自动改档位或开启测量')
    p.add_argument('path',choices=('meter','wave'))
    p.add_argument('-n',type=int,default=100,help='总条数，1 至 100000')
    p.add_argument('--group',type=int,choices=(1,2,3,4),default=1,help='4K 波形每批条数。仪器读数只能为 1')
    p.add_argument('--interval-ms',type=int,default=0,help='每次请求完成后多等的毫秒数')
    p=sub.add_parser('speed',help='仅测实际读回能力，绝不更改档位')
    p.add_argument('path',choices=('screen','query','meter','trace','wave','burst'))
    p.add_argument('-n',type=int,default=10,help='请求次数，1 到 200')
    return ap
def show(obj):print(json.dumps(obj,ensure_ascii=False,indent=2))
def clean(obj):
    return {k:v for k,v in obj.items() if k not in ('ticket','session','boot')}
def stats(items):
    a=sorted(items)
    return dict(median=round(statistics.median(a),3),p95=round(a[math.ceil(.95*len(a))-1],3),max=round(a[-1],3))
def speed(c,path,n):
    if not 1<=n<=200:raise ValueError('1..200 requests')
    status=c.status()
    if not status['kind'] or status['frameAge']>2200:raise InstrumentError('没有新画面，请检查面板与数据线')
    times=[];captures=0;byte_count=0;measure=[];seen=set();previous=None;skipped=0;session=None
    start=time.perf_counter()
    for idx in range(n):
        t=time.perf_counter()
        if path=='screen':
            expiry=t+5
            while True:
                state,packet=c.watch(previous)
                if state['boot']!=status['boot']:raise InstrumentError('测速期间开发板重启')
                if packet:
                    h,_=parse_wire(packet)
                    key=(h['session'],h['seq'])
                    if key not in seen:
                        if previous and h['seq']>previous['seq']:skipped+=h['seq']-previous['seq']-1
                        seen.add(key);byte_count+=len(packet);captures+=1;previous=state;break
                if time.perf_counter()>expiry:raise InstrumentError('画面已停，未计入重复帧')
                time.sleep(.025)
        else:
            if path=='query':bufs=c.batch(':TIM:SCAL?',':ACQ:SRAT?',':ACQ:POIN?',':RUN?')
            elif path=='meter':
                r=c.measure()
                if r['state']!='values' or not any(any(v is not None for v in fields.values()) for fields in r['channels'].values()):
                    raise InstrumentError('测量项没有有效值，请先在示波器上开启测量并等待读数稳定')
                bufs=[]
            elif path=='trace':
                display=c.trace();bufs=[b''.join(display.packets)]
            elif path=='wave':bufs=[c.capture()]
            elif path=='burst':bufs=c.burst(4)
            else:raise ValueError('unknown path')
            if path in ('wave','burst'):
                for rec in bufs:decode(rec)
            if session is not None and session!=c.last['session']:raise InstrumentError('控制会话已改变，结果作废')
            session=c.last['session']
            byte_count+=sum(map(len,bufs)) if bufs else c.last['payload_bytes']
            captures+=len(bufs) if bufs else 1
            measure.append(display.info['trace_scope_ms'] if path=='trace' else c.last['scope_ms'])
        times.append((time.perf_counter()-t)*1000)
    wall=time.perf_counter()-start
    end=c.status()
    if status['boot']!=end['boot'] or end['uptime']<status['uptime']:raise InstrumentError('本轮开发板重启，结果作废')
    name={'screen':'distinct_screen_seq','wave':'records','trace':'display_sets','meter':'measurement_sets','burst':'records','query':'answers'}[path]
    return dict(mode=path,unit=name,requests=n,count=captures,seconds=round(wall,4),
                per_second=round(captures/wall,3),payload_total_bytes=byte_count,
                payload_KiB_per_s=round(byte_count/1024/wall,2),roundtrip_ms=stats(times),
                scope_ms=stats(measure) if measure else None,post_reset=end.get('reset'),
                skipped_sequences=skipped if path=='screen' else None,
                send_error_delta=end.get('failed',0)-status.get('failed',0))
def run(c,a):
    if a.mode=='status':
        show({'board':clean(c.status()),'panel':clean(c.control())});return
    if a.mode=='read':
        labels=['time_s_div','ch1_V_div','ch2_V_div','ch1_on','ch2_on','rate_Sa_s','memory_points','run','trigger_source','generator_output','generator_Hz']
        values=c.batch(':TIM:SCAL?',':CHAN1:SCAL?',':CHAN2:SCAL?',':CHAN1:DISP?',':CHAN2:DISP?',':ACQ:SRAT?',':ACQ:POIN?',':RUN?',':TRIG:EDGE:SOUR?',':DDS:SWIT?',':DDS:FREQ?')
        show(dict(zip(labels,(x.decode('ascii').strip('\0\r\n ') for x in values))));return
    if a.mode=='measure':
        r=c.measure(a.items)
        if r['state']=='waiting' and a.items!='current':
            time.sleep(.15);r=c.measure()
        show(r);return
    if a.mode=='query':
        if '?' not in a.command:raise ValueError('这里只接受查询')
        raw=c.query_bytes(a.command)
        if raw.startswith(b'#') or len(raw)>3000:
            print('二进制或长回复，共 %d 字节。需要原始数据请使用 Python 接口。'%len(raw))
        else:
            text=raw.decode('ascii').strip('\r\n\0')
            if a.command.strip().upper()=='*IDN?':
                fields=text.split(',')
                if len(fields)>2:fields[2]='[已隐藏]'
                text=','.join(fields)
            print(text)
        return
    if a.mode=='set':print('仪器回读',c.write_verify(a.command,a.query));return
    if a.mode=='key':c.key(a.name);print('已送出，请核对仪器画面');return
    if a.mode=='turn':c.turn(a.knob,a.direction);print('已送出，请核对仪器画面');return
    if a.mode=='preset':
        from scope_setup import operate
        dest=session_dir()
        print('输出目录',dest,flush=True)
        show(operate(c,a.operation,getattr(a,'path',None),dest));return
    if a.mode=='screen':
        state=c.status()
        if state['frameAge']>2200:raise InstrumentError('当前画面过期')
        raw=c.screen()
        screen=png(raw)
        target=session_dir()/'screen.png'
        target.write_bytes(screen);print(target);return
    if a.mode=='trace':
        trace=c.trace(timed=a.timed)
        target=session_dir()
        trace.save(target)
        print(target);show(trace.info);return
    if a.mode=='wave':
        if a.progressive:
            if not (a.long or a.direct):raise ValueError('请同时指定 --long 或 --direct')
            from progressive import acquire
            dest=session_dir()
            print('输出目录',dest,flush=True)
            show(acquire(c,dest,lambda n,total:print('已收 %d / %d 字节'%(n,total),flush=True),direct=a.direct))
            return
        if a.long or a.direct:items=[c.record(lambda n,total:print('已收 %d / %d 字节'%(n,total),flush=True),direct=a.direct)]
        elif a.burst:items=c.burst(a.burst)
        else:items=[c.capture()]
        result={'transport':clean(c.last),'records':[]}
        dest=session_dir()
        for i,record in enumerate(items,1):
            name='wave-%03d.bin'%i
            (dest/name).write_bytes(record)
            entry=dict(file=name,sha256=hashlib.sha256(record).hexdigest(),bytes=len(record))
            try:entry['settings']=decode(record)
            except ValueError as exc:entry['decode_error']=str(exc)
            result['records'].append(entry)
        (dest/'capture.json').write_text(json.dumps(result,indent=2),encoding='utf8')
        print(dest);show(result);return
    if a.mode=='log':
        from stream import save_stream
        target=session_dir()
        print('输出目录',target,flush=True)
        show(save_stream(c,target,a.path,a.n,a.group,a.interval_ms));return
    if a.mode=='speed':
        result=speed(c,a.path,a.n)
        target=session_dir()/'speed.json'
        target.write_text(json.dumps(result,indent=2),encoding='utf8')
        print(target);show(result);return
    raise ValueError(a.mode)
def main():
    args=command_line().parse_args()
    try:run(Scope(host=args.host),args)
    except KeyboardInterrupt:
        print('已停止，保留此前完整读回的数据。',file=sys.stderr);return 130
    except (InstrumentError,ValueError,OSError,KeyError) as exc:
        print('未完成。'+str(exc),file=sys.stderr);return 2
    return 0
if __name__=='__main__':raise SystemExit(main())
