"""Run after attachment, by explicit request only. Reads frames and selected queries.
No setup changes, capture requests, source commands or automatic retries.
"""
from __future__ import annotations
from pathlib import Path
import argparse,datetime as dt,hmac,json,re,statistics,sys,time
from air import session_dir
from scopeair import Scope,InstrumentError,parse_wire,LAN_VERSION
from screen import rgb565

def require(valid,reason):
    if not valid:raise InstrumentError(reason)
def known_id():
    path=Path(__file__).resolve().parents[1]/'private/cache_system.inf'
    require(path.is_file() and path.resolve()==path,'请在 private 目录放入本机已核对的 cache_system.inf')
    doc=path.read_bytes()
    v=re.findall(rb'(?m)^[ \t]*Serial[ \t]*=[ \t]*([A-Za-z0-9_-]{6,40})[ \t]*\r?$',doc)
    require(len(v)==1,'设备信息基准缺失或不唯一')
    return v[0]
def current_status(st):
    return {k:st.get(k) for k in ('version','ip','link','usb','writes','commits','uptime','reset','frameAge','prev_stage','prev_bytes','power_qdbm','failed')}
def run(c,mode,seconds,events):
    if mode not in ('view','control','source') or not 1<=seconds<=300:raise ValueError('view / control / source, 1..300 s')
    first=c.status()
    events['start']=current_status(first)
    require(first['version']==LAN_VERSION and first['usb']==1,'请核对局域网板版本和 USB 初始化状态')
    require(first.get('kind') and first['frameAge']<2200,'画面未更新，请核对前口数据线和示波器面板模式')
    start=time.monotonic();previous=None;rcv=[];sizes=[];lost=0;sid=None;lastseq=None;cost=[]
    initial_control=None
    while time.monotonic()-start<seconds or not rcv:
        require(time.monotonic()-start<seconds+5,'没有收到画面')
        s,p=c.watch(previous);previous=s
        require(first['boot']==s['boot'],'无线板发生重启')
        require(s['frameAge']<2200,'画面过期')
        ct=s['control']
        require(bool(ct['source'])==(mode=='source') and not ct['pending'],'请先确认输出权限与指定模式一致，并等当前命令结束')
        require(bool(ct['enabled'])==(mode!='view'),'面板当前模式与检查模式不符')
        if mode!='view':
            require(ct['io'] and ct['session'],'未启用本机控制接口')
            if initial_control is None:initial_control=ct['session']
            require(initial_control==ct['session'],'控制会话已改变')
        if p:
            h,_=parse_wire(p)
            cost.append((h['rate']&65535,h['points']&65535,h['points']>>16,(h['rate']>>16)&255))
            require(len(rgb565(p))==768000,'屏幕像素不完整')
            if lastseq is not None:
                require(h['session']==sid and h['seq']>lastseq,'帧序号回退或会话改变')
                lost+=h['seq']-lastseq-1
            lastseq=h['seq'];sid=h['session'];sizes.append(len(p));rcv.append(time.monotonic())
        time.sleep(.008 if p else .024)
    events['screen']={'received':len(rcv),'bytes_median':statistics.median(sizes),
                      'skipped':lost,'interval_s':round(rcv[-1]-rcv[0],4),
                      'fps':round((len(rcv)-1)/max(.001,rcv[-1]-rcv[0]),3)}
    require(len(rcv)>=2,'只收到一个画面，不能确认持续刷新')
    metrics=['capture_ms','encode_ms','previous_write_ms']
    events['screen']['timing_median']={key:statistics.median(c[i] for c in cost[1:]) for i,key in enumerate(metrics)}
    events['screen']['reader_codes']=sorted({x[-1] for x in cost})
    if mode!='view':
        expected=known_id()
        parts=[z.strip() for z in c.query_bytes('*IDN?').strip(b' \0\n\r').split(b',')]
        require(len(parts)==4 and parts[1].upper()==b'DSO2D15' and hmac.compare_digest(parts[2],expected),'型号或本机身份与备份不一致')
        require(parts[3]==b'3.0.1(250418.00)','应用版本与候选包不一致')
        events['identity_matches']=True
        vals=c.batch(':RUN?',':TIM:SCAL?',':CHAN1:SCAL?',':CHAN2:SCAL?',':ACQ:POIN?',':ACQ:SRAT?',':DDS:SWIT?')
        require(c.last['session']==initial_control,'查询时会话改变')
        source=vals[-1].strip().upper()
        require(source in (b'OFF',b'0',b'1',b'ON'),'无法确认信号源状态')
        events['readback']={'run':vals[0].strip().upper() in (b'1',b'ON'),'seconds_div':float(vals[1]),
                         'CH1_V_div':float(vals[2]),'CH2_V_div':float(vals[3]),'depth':int(vals[4]),
                         'sample_rate_Hz':float(vals[5]),'source_already_on':source in (b'1',b'ON')}
        if events['readback']['source_already_on']:events['notice']='信号源已处于输出状态。本程序未改动输出，请检查实物接线。'
    last=c.status()
    events['end']=current_status(last)
    require(last['boot']==first['boot'] and last['uptime']>=first['uptime'],'检查期间无线板重启')
    require(last['failed']==first['failed'],'检查期间传输失败')
    events['complete']=True
    return events
def main():
    p=argparse.ArgumentParser(description='ScopeAir 连接检查。不会修改设置或启用信号源。')
    p.add_argument('--host',help='指定开发板 IPv4 或配置中的 .local 名称')
    p.add_argument('mode',choices=('view','control','source'));p.add_argument('--seconds',type=int,default=15)
    a=p.parse_args()
    record={'mode':a.mode,'utc':dt.datetime.now(dt.timezone.utc).isoformat(timespec='seconds'),'complete':False}
    dest=session_dir()/'link-check.json'
    try:run(Scope(host=a.host),a.mode,a.seconds,record)
    except (InstrumentError,OSError,ValueError,KeyError,TypeError,KeyboardInterrupt) as e:
        record['error_type']=type(e).__name__
        if isinstance(e,InstrumentError):record['reason']=str(e)
    finally:
        print(dest)
        body=json.dumps(record,ensure_ascii=False,indent=2,allow_nan=False)
        print(body);dest.write_text(body+'\n',encoding='utf8')
    return 0 if record['complete'] else 2
if __name__=='__main__':raise SystemExit(main())
