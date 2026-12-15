"""Optional single-client loopback SCPI socket. Run explicitly, stop with Ctrl+C.
Only newline-delimited ASCII commands. No device discovery, LAN binding, retries or startup hooks.
"""
from __future__ import annotations
import argparse,json,socket,socketserver,sys
from scopeair import Scope,InstrumentError
LIMIT=255
def block(rec):
    """IEEE definite-length block, including one terminal LF for stream readers."""
    if not 0<len(rec)<=8000128:raise InstrumentError('invalid payload size')
    length=str(len(rec)).encode('ascii')
    return b'#'+str(len(length)).encode('ascii')+length+rec+b'\n'
def transport(scope,line:bytes)->bytes:
    """Return one line of text, exact binary response or nothing for a setter."""
    if not line.endswith(b'\n'):raise ValueError('missing LF')
    line=line[:-1].removesuffix(b'\r')
    if not 1<=len(line)<=LIMIT or any(x<32 or x>126 or x==59 for x in line):
        raise ValueError('expected one ASCII SCPI command')
    cmd=line.decode('ascii').strip()
    if not cmd:raise ValueError('empty command')
    question='?' in cmd
    if not question:
        scope.write(cmd)
        return b''
    canon=cmd.upper().lstrip(':')
    if canon in ('AIR:MEAS?','AIR:MEAS? BASIC','AIR:MEAS? ALL'):
        info=scope.measure(canon.partition(' ')[2] or 'current')
        return json.dumps(info,allow_nan=False,separators=(',',':')).encode('ascii')+b'\n'
    if canon=='AIR:SCREEN?':
        from screen import png
        view,payload=scope.watch()
        if not payload or view['frameAge']>2200:raise InstrumentError('no live image')
        return block(png(payload))
    if canon=='AIR:TRACE?':
        return block(b''.join(scope.trace().packets))
    if canon=='AIR:DEEP?':
        return block(scope.record())
    if canon=='AIR:WAVE?' or canon.startswith('AIR:BURST? '):
        # Hantek's first packet length differs from the assembled length.
        # All extended binary queries use an IEEE 488.2 definite-length block.
        rec=scope.capture() if canon=='AIR:WAVE?' else scope.query_bytes(cmd)
        return block(rec)
    response=scope.query_bytes(cmd)
    if response.startswith(b'#'):return response
    return response.rstrip(b'\r\n\0')+b'\n'
class Handler(socketserver.StreamRequestHandler):
    timeout=30
    def handle(self):
        while True:
            try:
                buf=self.rfile.readline(LIMIT+3)
                if not buf:break
                reply=transport(self.server.scope,buf)
                if reply:self.wfile.write(reply)
            except (InstrumentError,ValueError,UnicodeError):
                # Do not keep sending queued commands after an ambiguous transaction.
                self.wfile.write(b'-410,"ScopeAir rejected or could not confirm command"\n')
                return
            except (TimeoutError,OSError):return
class LocalServer(socketserver.TCPServer):
    request_queue_size=1
    def __init__(self,scope,port=5025):
        self.scope=scope
        super().__init__(('127.0.0.1',port),Handler)
    def server_bind(self):
        if hasattr(socket,'SO_EXCLUSIVEADDRUSE'):
            self.socket.setsockopt(socket.SOL_SOCKET,socket.SO_EXCLUSIVEADDRUSE,1)
        super().server_bind()
def main():
    p=argparse.ArgumentParser(description='ScopeAir 本机 SCPI 服务。只监听 127.0.0.1，按 Ctrl+C 退出。')
    p.add_argument('--host',help='指定开发板 IPv4 或配置中的 .local 名称')
    p.add_argument('--port',type=int,default=5025)
    args=p.parse_args()
    if not 1024<=args.port<=65535:p.error('port must be 1024..65535')
    try:
        c=Scope(host=args.host)
        status=c.control()
        if not status.get('enabled') or not status.get('io'):
            raise InstrumentError('请先在仪器上选择 ScopeAir Control')
        if status.get('source'):print('注意，仪器已允许控制信号源输出。')
        with LocalServer(c,args.port) as srv:
            print('TCPIP0::127.0.0.1::%d::SOCKET    Ctrl+C 退出'%args.port,flush=True)
            print('本机的其他程序也能访问该端口。只在需要时开启。',flush=True)
            srv.serve_forever()
    except KeyboardInterrupt:pass
    except (InstrumentError,OSError,ValueError) as exc:
        print('接口未开启，'+str(exc),file=sys.stderr);return 2
    return 0
if __name__=='__main__':raise SystemExit(main())
