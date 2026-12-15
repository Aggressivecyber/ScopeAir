"""ScopeAir LAN. Direct HTTP only, no proxies, redirects or automatic command retries."""
from __future__ import annotations
from dataclasses import dataclass
from ipaddress import IPv4Address, IPv4Network
from pathlib import Path
from urllib.parse import urlencode
import math,http.client,json,re,socket,struct,threading,time,zlib

LAN_VERSION = '0.8.0-lan'
LOOPBACK = '127.0.0.1'
SITE_HEADER = Path(__file__).resolve().parents[1] / 'private' / 'site.h'

class InstrumentError(RuntimeError):
    pass

@dataclass(frozen=True)
class Site:
    device: str
    network: IPv4Network
    gateway: IPv4Address
    fixed: str | None
    name: str

    def address(self, host):
        try:
            ip = IPv4Address(host)
        except ValueError:
            ip = None
        if (ip is None or str(ip) != host or ip not in self.network or
                ip in (self.network[0], self.gateway, self.network[-1])):
            raise ValueError(f'请指定 {self.network} 内的开发板 IPv4 地址或 {self.name}')
        return host

    def resolve(self, host):
        if host != self.name:
            return self.address(host)
        # Resolve once. Never forward a ticket to a second DNS answer.
        try:
            results = socket.getaddrinfo(self.name, 80, socket.AF_INET, socket.SOCK_STREAM)
        except OSError as exc:
            raise InstrumentError('无法解析设备名') from exc
        addresses = {entry[4][0] for entry in results}
        if len(addresses) != 1:
            raise InstrumentError('未找到唯一的 IPv4 地址')
        return self.address(addresses.pop())

def load_site():
    """Read only the seven LAN definitions shared with the board. Never execute a header."""
    try:
        fields = {}
        for line in SITE_HEADER.read_text(encoding='utf-8-sig').splitlines():
            match = re.fullmatch(r'\s*#\s*define\s+SCOPE_(ID|NET_[ABC]|HOST|GATEWAY|NAME)\s+(.+?)\s*', line)
            if match:
                key, value = match.groups()
                if key in fields:
                    raise ValueError
                fields[key] = value
        if (not re.fullmatch(r'"[0-9a-f]{32}"', fields['ID']) or
                not re.fullmatch(r'"[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?"', fields['NAME'])):
            raise ValueError
        octets = [fields[k] for k in ('NET_A', 'NET_B', 'NET_C', 'GATEWAY', 'HOST')]
        if not all(re.fullmatch(r'0|[1-9][0-9]{0,2}', x) for x in octets):
            raise ValueError
        a, b, c, gateway, host = map(int, octets)
        if not (a == 10 or (a == 172 and 16 <= b <= 31) or (a == 192 and b == 168)):
            raise ValueError
        if not (0 < gateway < 255 and host < 255 and gateway != host):
            raise ValueError
        network = IPv4Network(f'{a}.{b}.{c}.0/24')
        return Site(fields['ID'][1:-1], network, network[gateway],
                    str(network[host]) if host else None, fields['NAME'][1:-1]+'.local')
    except (KeyError, OSError, ValueError):
        raise InstrumentError('缺少或无法识别 private/site.h，请使用与开发板一致的局域网配置。') from None

def parse_wire(packet:bytes,expected:int|None=None):
    if not 512<len(packet)<=768512:raise InstrumentError('bad wire size')
    h=struct.unpack_from('<8sHHHH12I',packet)
    magic,ver,kind,w,height,seq,n,rate,mask,points,sid,ack,result,key,value,actual,crc=h
    if magic!=b'SCOPEAIR' or ver!=1 or (expected is not None and kind!=expected) or not seq or n!=len(packet)-512:
        raise InstrumentError('invalid frame')
    body=memoryview(packet)[512:]
    if zlib.crc32(body,zlib.crc32(packet[:60]))!=crc:raise InstrumentError('CRC mismatch')
    return dict(kind=kind,width=w,height=height,seq=seq,n=n,rate=rate,mask=mask,points=points,
                session=sid,ack=ack,result=result,setting=key,choice=value,actual=actual),body

def parse_answer(packet:bytes,session:int,count:int,last:int):
    h,body=parse_wire(packet,5)
    if h['session']!=session or h['ack']<=last or h['setting']!=15 or h['choice']!=count or h['actual']!=len(body):
        raise InstrumentError('reply identity mismatch; not resending')
    if h['result']!=1:
        if len(body)==12 and body[:4]==b'SAE!':
            k,code=struct.unpack_from('<II',body,4)
            why={1:'local instrument unavailable',2:'panel inactive or timeout',3:'write unconfirmed',4:'reply too large',
                 5:'reply interrupted',6:'query returned no data',7:'fast capture requires 4K or 40K memory depth',8:'no capture available',9:'raw record changed or incomplete',10:'another waveform reader is active or lock unavailable',11:'front panel input unavailable',12:'burst mode requires 4000 points',13:'unsupported measurement reply'}.get(code,'unknown')
            raise InstrumentError(f'command {k}, {why}; previous commands may have taken effect')
        raise InstrumentError('scope did not confirm the transaction')
    if len(body)<12 or body[:4]!=b'SA06' or struct.unpack_from('<I',body,4)[0]!=count:
        raise InstrumentError('bad answer count')
    answers=[];i=8
    for _ in range(count):
        if len(body)-i<4:raise InstrumentError('short reply header')
        n=struct.unpack_from('<I',body,i)[0];i+=4
        if n>len(body)-i:raise InstrumentError('short reply data')
        answers.append(bytes(body[i:i+n]));i+=n
    if i!=len(body):raise InstrumentError('extra reply data')
    return h,answers

MEASURE_NAMES=tuple(('FREQ PERI VAVG VMAX VMIN VPP VTOP VMID VBASE VAMP RMS OVER PRES PERIRMS PERIMEAN '
                     'RTIM FTIM PPUL NPUL PDUT NDUT FRR FFF FOV RPRE BWID FRF FFR LRR LRF LFR LFF').split())
MEASURE_CHANNELS=('CH1','CH2','CH3','CH4','MATH')
def decode_measurements(data):
    """Values in phoenix's native measurement units. Filter absent channels and invalid results."""
    if data in (b'\0',b'\2'):return {'state':'off' if data==b'\0' else 'waiting','channels':{},'displayed':[]}
    if not 1307<=len(data)<=1371 or data[0]!=1 or len(data)!=1307+2*data[1306]:
        raise InstrumentError('invalid measurement block')
    values={};positions=[]
    for j,name in enumerate(MEASURE_CHANNELS):
        base=1+261*j
        present,mask=struct.unpack_from('<BI',data,base)
        if present>1:raise InstrumentError('invalid channel availability')
        if not present or not mask:continue
        d=struct.unpack_from('<32d',data,base+5)
        values[name]={k:(v if math.isfinite(v) and abs(v)<=1e30 else None)
                      for i,(k,v) in enumerate(zip(MEASURE_NAMES,d)) if (mask>>i)&1}
    for pos in range(1307,len(data),2):
        ch,item=data[pos:pos+2]
        if ch>=5 or item>=32:raise InstrumentError('invalid displayed item')
        positions.append([MEASURE_CHANNELS[ch],MEASURE_NAMES[item]])
    return {'state':'values','channels':values,'displayed':positions}

class Scope:
    """Scope() checks the default IP then mDNS. An explicit host disables fallback."""
    def __init__(self,host=None,port=None,timeout=12):
        if port is not None and (type(port) is not int or not 1 <= port <= 65535):
            raise ValueError('invalid port')
        if host == LOOPBACK:
            # In-memory test subclasses override _request and do not need a listening port.
            self._ip = LOOPBACK
        else:
            if port not in (None, 80):
                raise ValueError('ScopeAir LAN only supports port 80')
            self._site = load_site()
            if host is not None and host != self._site.name:
                self._site.address(host)
            self._ip = None
            port = 80
        self._target = host
        self.port=port;self.timeout=timeout;self.cached=None
        self.last={};self._view=None;self._lock=threading.RLock()

    @property
    def host(self):
        return self._ip or self._target or self._site.fixed or self._site.name

    def _identify(self):
        # Only the initial read-only status probe may try a second address.
        auto = self._ip is None and self._target is None and self._site.fixed is not None
        failures = []
        for name in ((self._site.fixed, self._site.name) if auto else (self.host,)):
            try:
                ip = self._site.resolve(name)
                if auto and name == self._site.name and ip == self._site.fixed:
                    continue
                reply = self._exchange(ip, '/status')
                if reply[0] != 200:
                    raise InstrumentError(f'HTTP {reply[0]}')
                state = json.loads(reply[1])
                if (not isinstance(state, dict) or state.get('device') != self._site.device or
                        state.get('version') != LAN_VERSION or state.get('ip') != ip or
                        state.get('link') not in ('static', 'dhcp')):
                    raise InstrumentError('设备编号、固件或局域网地址不符')
            except (InstrumentError, ValueError, RecursionError) as exc:
                failures.append(f'{name} ({exc})')
                continue
            self._ip = ip
            return reply
        raise InstrumentError('未确认本机 ScopeAir。' + '，'.join(failures) +
                              '。请核对路由器中的开发板地址，可用 --host 指定。')

    def _request(self,path,body=None,headers=None):
        with self._lock:
            if self.port is None:
                raise ValueError('loopback HTTP tests require an explicit port')
            try:
                if self._ip is None or (self._ip != LOOPBACK and path == '/status'):
                    reply = self._identify()
                    if path == '/status':
                        return reply
                return self._exchange(self._ip, path, body, headers)
            except (InstrumentError, ValueError):
                self.cached = None
                raise

    def _exchange(self,ip,path,body=None,headers=None):
        # Explicit connection: never inherit HTTP(S)_PROXY, never follow a redirect.
        timeout = self.timeout
        if path == '/status' and self._ip is None:
            timeout = min(3, timeout) if timeout is not None else 3
        conn=http.client.HTTPConnection(ip,self.port,timeout=timeout)
        try:
            conn.request('GET' if body is None else 'POST',path,body=body,headers=headers or {})
            r=conn.getresponse()
            if ip != LOOPBACK and r.getheader('X-Scope-Device') != self._site.device:
                raise InstrumentError('设备响应标识不符，已停止操作')
            limit = 16384 if path == '/status' else 1600000
            content=r.read(limit+1)
            if len(content)>limit:raise InstrumentError('size limit')
            if path.startswith('/watch?'):
                self._view=json.loads(r.getheader('X-Scope-View','null'))
            if r.length is not None and r.length>0:raise InstrumentError('truncated HTTP body')
            return r.status,content,int(r.getheader('X-Scope-Ticket','0'))
        except (OSError,http.client.HTTPException) as ex:
            raise InstrumentError('connection interrupted; do not blindly repeat a write') from ex
        finally:conn.close()
    def _get(self,path):
        status,body,_=self._request(path)
        if status!=200:raise InstrumentError(f'{path} returned HTTP {status}')
        return body
    def status(self):
        return json.loads(self._get('/status'))
    def control(self):
        return json.loads(self._get('/control'))
    def _acquire(self,fast=False):
        if fast and self.cached:
            expiry,c=self.cached;self.cached=None
            if time.perf_counter()<expiry:return c
        self.cached=None
        c=self.control()
        if not c.get('enabled') or not c.get('ticket') or c['pending']:
            raise InstrumentError('select ScopeAir Control on the panel; wait for a live screen and idle channel')
        if fast and not c.get('io'):raise InstrumentError('请核对示波器端控制程序和固件版本')
        return c
    def batch(self,*commands):
        """Submit one batch, return the exact binary replies, one per command, b'' for no reply."""
        with self._lock:
            if not 1<=len(commands)<=12:raise ValueError('1..12 commands per request')
            values=[]
            for command in commands:
                raw=command.strip(' \t\r\n').encode('ascii')
                if not raw or len(raw)>255 or any(x<32 or x>126 or x==59 for x in raw):
                    raise ValueError('one ASCII command per argument; no embedded control characters or semicolons')
                values.append(raw)
            data=b'\n'.join(values)
            if len(data)>472:raise ValueError('command batch exceeds 472 bytes')
            start=time.perf_counter()
            c=self._acquire(True)
            status,body,ticket=self._request('/io?'+urlencode({'session':c['session'],'frame':c['frame']}),data,
                  {'Content-Type':'text/plain','X-Scope-Ticket':str(c['ticket'])})
            grant=None
            while status==202:
                waiting=json.loads(body)['id']
                if grant is None:grant=waiting
                if grant!=waiting or not grant or time.perf_counter()-start>17:
                    raise InstrumentError('unconfirmed response; command was not repeated')
                time.sleep(.04)
                status,body,ticket=self._request('/answer?'+urlencode({'session':c['session'],'id':grant}))
            if status!=200:
                raise InstrumentError(f'HTTP {status} after submit. Check command, panel and connection; not resending.')
            h,replies=parse_answer(body,c['session'],len(values),c['ack'])
            if grant is not None and grant!=h['ack']:raise InstrumentError('stale reply')
            end=time.perf_counter()
            self.last={'session':h['session'],'id':h['ack'],'scope_ms':h['rate'],'elapsed_ms':round((end-start)*1000,3),
                       'payload_bytes':sum(map(len,replies)),'commands':len(values)}
            if ticket and end-start<1.5:
                c.update(frame=h['seq'],ack=h['ack'],ticket=ticket)
                self.cached=(end+.55,c)
            return replies
    def query_bytes(self,command):
        return self.batch(command)[0]
    def query(self,command):
        return self.query_bytes(command).rstrip(b'\0\r\n').decode('ascii')
    def write(self,command):
        if '?' in command:raise ValueError('use query() or query_bytes()')
        self.batch(command)
    def write_verify(self,command,readback):
        """Execute the setter and its readback together. Return the actual instrument answer."""
        if '?' in command or '?' not in readback:raise ValueError('expected a setter and a query')
        return self.batch(command,readback)[1].rstrip(b'\0\r\n').decode('ascii')
    def key(self,name):
        """Tap one supported measurement key. Transport acknowledgement is not a setting readback."""
        name=name.strip().upper()
        if name not in ('TRIGGER','ACQUIRE','DISPLAY','HORIZONTAL','DECODE','CH1','CH2','MATH','MEASURE',
                        'AUTO','SINGLE','RUN','FORCE','CURSOR'):
            raise ValueError('unsupported measurement key')
        self.write(':AIR:KEY '+name)
    def turn(self,knob,direction):
        """One physical detent (+1/-1) or push (0). Watch the display or query back after use."""
        knob=knob.strip().upper()
        if knob not in ('CH1POS','CH2POS','HPOS','LEVEL','CH1SCALE','CH2SCALE','TBASE') or direction not in (-1,0,1):
            raise ValueError('use one named knob and -1, 0 or +1')
        self.write(':AIR:KEY '+knob+{-1:'-',0:'.PUSH',1:'+'}[direction])
    def watch(self,previous=None):
        """Single request. Returns (state, frame or None). Pass the last state to skip repeated frames."""
        with self._lock:
            flags=previous or {}
            form=urlencode(dict(boot=int(flags.get('boot',0)),frame=int(flags.get('seq',0))))
            self._view=None
            body=self._get('/watch?'+form)
            status=self._view
            if not isinstance(status,dict) or 'control' not in status:raise InstrumentError('missing preview state')
            if not body:
                if status.get('kind') and (status['boot'],status['seq'])!=(flags.get('boot'),flags.get('seq')):
                    raise InstrumentError('missing changed frame')
                return status,None
            h,_=parse_wire(body)
            if ((h['seq'],h['kind'])!=(status['seq'],status['kind']) or
                struct.unpack_from('<I',body,60)[0]!=status['check'] or
                h['kind'] not in (1,2,6) or (h['width'],h['height'])!=(800,480)):
                raise InstrumentError('preview status or geometry mismatch')
            return status,body
    def measure(self,items='current'):
        """One acquisition frame, no waveform download. BASIC or ALL enables corresponding items.
        Current just reads existing measurement selections. May report off or waiting.
        """
        mode=items.strip().lower()
        if mode not in ('current','basic','all'):raise ValueError('measurement items: current, basic or all')
        cmd=':AIR:MEAS?'+('' if mode=='current' else ' '+mode.upper())
        return decode_measurements(self.query_bytes(cmd))
    def trace(self,*,timed=False):
        """Display points at current depth. A decimated view for preview, no ADC continuity claim."""
        from display_trace import get_trace
        with self._lock:return get_trace(self,timed=timed)
    def screen(self):
        packet=self._get('/frame')
        h,_=parse_wire(packet)
        if h['kind'] not in (1,2,6) or (h['width'],h['height'])!=(800,480):raise InstrumentError('not a screen')
        return packet
    def record(self,progress=None,*,direct=False,on_page=None):
        """One full acquisition, including its 128-byte header. No repeated trigger on error.
        Optional on_page(offset, total, bytes) receives a CRC-checked contiguous
        prefix of this record one page at a time. Offset zero includes the header.
        Page data is provisional until this method finishes. Do not send commands
        from inside either callback. A callback exception aborts subsequent requests.
        """
        if on_page is not None and not callable(on_page):raise ValueError('on_page must be callable')
        with self._lock:
            method=16 if direct else 4
            first=self._acquire()
            blob=bytearray()
            capture=None;expected_total=0
            start=time.perf_counter()
            for page in range(1,17):
                c=self._acquire() if page>1 else first
                if c['session']!=first['session']:raise InstrumentError('new instrument session')
                form=urlencode(dict(session=c['session'],frame=c['frame'],setting=method,choice=page)).encode()
                code,answer,_=self._request('/control',form,{'Content-Type':'application/x-www-form-urlencoded',
                        'X-Scope-Ticket':str(c['ticket'])})
                if code!=202:raise InstrumentError('record request not accepted')
                grant=json.loads(answer)['id']
                if page==1:capture=grant
                end=time.perf_counter()+(365 if page==1 else 95)
                while True:
                    time.sleep(.045)
                    state=self.control()
                    if not state['pending']:break
                    if state['pending']!=grant or time.perf_counter()>end:raise InstrumentError('record unconfirmed')
                if not state['enabled'] or state['session']!=first['session'] or state['ack']!=grant or state['result']!=1:
                    raise InstrumentError('record stopped or refused')
                h,data=parse_wire(self._get('/record'),4)
                if page==1:expected_total=h['actual']
                if (not 2128<=expected_total<=8000128 or h['session']!=first['session'] or h['ack']!=grant or
                    h['points']!=capture or h['setting']!=method or h['choice']!=page or h['result']!=1 or
                    h['actual']!=expected_total or h['rate']!=expected_total or h['mask']!=len(blob) or
                    len(data)!=min(524288,expected_total-len(blob))):
                    raise InstrumentError('record identity mismatch')
                if page==1:
                    head=bytes(data[:128])
                    if (head[:2]!=b'#9' or not head[2:29].isdigit() or int(head[11:20])!=expected_total-128 or
                        int(head[20:29]) or not 128<int(head[2:11])<=expected_total or
                        head[75:79] not in (b'1000',b'0100',b'1100') or (expected_total-128)%(2000*head[75:79].count(b'1'))):
                        raise InstrumentError('first native record header mismatch')
                offset=len(blob)
                blob.extend(data)
                if on_page:on_page(offset,expected_total,bytes(data))
                if progress:progress(len(blob),expected_total)
                if len(blob)==expected_total:
                    if blob[:2]!=b'#9' or not blob[2:29].isdigit() or int(blob[11:20])!=len(blob)-128 or int(blob[20:29]):
                        raise InstrumentError('native record header mismatch')
                    self.last=dict(wave_bytes=len(blob),pages=page,direct=direct,elapsed_ms=round((time.perf_counter()-start)*1000,2))
                    return bytes(blob)
            raise InstrumentError('record incomplete')
    def capture(self):
        """Fetch one 4K or 40K acquisition in a single transaction. Reading a record may briefly pause acquisition."""
        raw=self.query_bytes(':AIR:WAVE?')
        if not 2128<=len(raw)<=80128 or raw[:2]!=b'#9' or not raw[2:29].isdigit() or int(raw[11:20])!=len(raw)-128 or int(raw[20:29]):
            raise InstrumentError('invalid fast record')
        return raw
    def burst(self,count=4):
        """2..4 full 4K records per request. Capture offsets are from the ARM monotonic clock.
        They are completion times, not trigger times. Acquisitions may be non-contiguous or identical.
        """
        if type(count) is not int or not 2<=count<=4:raise ValueError('burst count 2..4')
        with self._lock:
            data=self.query_bytes(':AIR:BURST? '+str(count))
            if data[:4]!=b'BRS1' or len(data)<8 or struct.unpack_from('<I',data,4)[0]!=count:raise InstrumentError('burst identity')
            at=8;times=[];records=[]
            for _ in range(count):
                if at+8>len(data):raise InstrumentError('short burst')
                completed,n=struct.unpack_from('<II',data,at);at+=8
                if n not in (4128,8128) or n+at>len(data) or (times and completed<times[-1]):
                    raise InstrumentError('burst metadata')
                raw=data[at:at+n];at+=n
                if raw[:2]!=b'#9' or not raw[2:29].isdigit() or int(raw[11:20])!=n-128 or int(raw[20:29]):
                    raise InstrumentError('incomplete burst')
                if records and (raw[31:88]!=records[0][31:88] or n!=len(records[0])):raise InstrumentError('settings changed')
                records.append(raw);times.append(completed)
            if at!=len(data):raise InstrumentError('trailing data')
            self.last.update(records=count,completed_ms=times)
            return records
    def stream(self,count=1,interval=0.0):
        """Bounded capture iterator. Start the next request only after the prior record is consumed."""
        if not 1<=count<=1000000 or interval<0:raise ValueError('invalid count or spacing')
        for i in range(count):
            if i and interval:time.sleep(interval)
            yield self.capture()
