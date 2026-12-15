"""Execute the built ARM ELF against mocked Linux syscalls. No real media or instrument."""
import os, re, struct, sys, zlib
from pathlib import Path
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_INTR
from unicorn.arm_const import UC_ARM_REG_SP, UC_ARM_REG_R7
from unicorn.arm_const import UC_ARM_REG_R0 as R0, UC_ARM_REG_R1 as R1, UC_ARM_REG_R2 as R2
from unicorn.arm_const import UC_ARM_REG_R3 as R3

def le(value):return struct.pack('<I',value)
def u32(data,offset):return struct.unpack_from('<I',data,offset)[0]
def wire_control(sid,ack,seq,key,idx):
    data=struct.pack('<8sIIIII',b'SACTRL01',sid,ack,seq,key,idx)
    return data+le(zlib.crc32(data))+bytes(512-32)
def wave(total):
    head=bytearray(128)
    head[:29]=b'#9%09d%09d000000000'%(min(4128,total+128),total)
    head[31:47]=struct.pack('<Qhhhh',200000000,25,-25,0,0)
    head[47:75]=b'5.0e-011.0e+001.0e+001.0e+00'
    head[75:88]=b'11001.250e+08'
    assert len(head)==128
    return bytes(head)+(bytes(range(256))*((total+255)//256))[:total]

ACTIVE='/tmp/scopeair.active'
RUN=ACTIVE+'/run'
BOUND='/tmp/scopeair.bind/active'
STOP='/tmp/scopeair.manual'
ID='/mnt/udisk/SCOPEID.BIN'
SLOT='/mnt/udisk/SCOPEAIR.BIN'
MARK=os.environ.get('SCOPEAIR_SIM_ID','').encode('ascii')
BLOCKED=('/tmp/dsomod-safeboot','/tmp/dsomod-nomods','/tmp/dsomod-safe-mode',
         '/tmp/kill_my_daemons','/dso/var/run','/tmp/dsomod-pkg.lock','/tmp/dsomod_restore.ready',
         '/tmp/dsomod_phoenix_stopped','/mnt/udisk/dsomod_safe','/mnt/udisk/dsomod_menu')
# Force a session collision with the already pending output command.
OLD=((100000<<12)^1211^(54<<16))&0xffffffff
def setter(sid):
    cmd=b':DDS:SWITch OFF'
    head=wire_control(sid,1,1,15,1)[:32]+le(len(cmd))
    return (head+le(zlib.crc32(head+cmd))+cmd).ljust(512,b'\0')

def trial(case,watch=True):
    elf_file=Path(sys.argv[1])
    u=Uc(UC_ARCH_ARM,UC_MODE_ARM)
    with elf_file.open('rb') as f:
        elf=ELFFile(f)
        entry=elf.header['e_entry']
        for part in elf.iter_segments():
            if part['p_type']!='PT_LOAD':continue
            addr=part['p_vaddr']
            size=part['p_memsz']
            u.mem_map(addr&~4095,((addr&4095)+size+4095)&~4095)
            if part['p_filesz']:u.mem_write(addr,part.data())
    base=0x400000;stack=base+0x18000
    u.mem_map(base,0x20000)
    u.reg_write(UC_ARM_REG_SP,stack)
    av=['scopeair','--auto-watch'] if watch else ['scopeair','--auto-source',SLOT]
    ptrs=[stack+128+i*128 for i in range(len(av))]
    for p,s in zip(ptrs,av):u.mem_write(p,s.encode()+b'\0')
    u.mem_write(stack,le(len(av))+b''.join(map(le,ptrs))+le(0))
    flags={BOUND,ID}
    if not watch:flags.update((ACTIVE,RUN))
    if case in BLOCKED or case in (STOP,ACTIVE):flags.add(case)
    if case=='no-bind':flags.remove(BOUND)
    if case in ('ordinary','missing','slow'):flags.remove(ID)
    data={'SCOPEID.BIN':MARK,'AIRCTRL.BIN':b'SACTRL01','SCOPEAIR.BIN':b'SCOPEAIR'}
    sizes={'SCOPEID.BIN':32,'SCOPEAIR.BIN':768512,'AIRCTRL.BIN':4096}
    if case=='bad-id':data['SCOPEID.BIN']=MARK[:-1]+b'X'
    if case=='newline':sizes['SCOPEID.BIN']+=1
    if case=='truncated':sizes['SCOPEID.BIN']-=1
    if case=='missing-ctrl':del data['AIRCTRL.BIN']
    if case=='short-ctrl':sizes['AIRCTRL.BIN']-=1
    if case=='wrong-slot':data['SCOPEAIR.BIN']=b'NOTSCOPE'
    if case=='ctrl-magic':data['AIRCTRL.BIN']=b'SACTRL00'
    if case=='short-slot':sizes['SCOPEAIR.BIN']-=1
    calls=[];starts=[];frames=[];pages=[];ids=[];notices=[];outcome=[];slots=[]
    direct=case in ('long-direct','short-direct')
    rec=wave(4000 if case in ('short-record','short-direct') else 800000)
    fds={};pos=0;tick=0;snap=None;pipe=bytearray();sid=0
    out=bytearray(768512);out[:8]=b'SCOPEAIR';replies=bytearray()
    def hook(m,irq,_):
        nonlocal tick,snap,pos,pipe,sid
        op=u.reg_read(UC_ARM_REG_R7)
        a,b,c=[u.reg_read(reg) for reg in (R0,R1,R2)]
        def ret(v):u.reg_write(R0,v&0xffffffff)
        def cs(p):return bytes(u.mem_read(p,128)).split(b'\0')[0].decode()
        if op==1:outcome.append(a);u.emu_stop();return
        if op==33:
            assert b==c==0
            return ret(0 if cs(a) in flags else -2)
        if op==162:
            tick+=1
            if watch:
                assert bytes(u.mem_read(a,8))==le(1)+le(0)
                if tick==9 and case=='slow':flags.add(ID)
                if case in ('replug','stop-replug'):
                    if tick==11:flags.remove(ID)
                    if tick==12 and case=='stop-replug':flags.add(STOP)
                    if tick==15:flags.add(ID)
                if tick>=100:flags.discard(BOUND)
            else:
                if len(frames)>=3 or tick>=8:flags.add(STOP)
            return ret(0)
        if op==39:
            assert watch and cs(a)==ACTIVE and b==0o700 and ACTIVE not in flags
            flags.add(ACTIVE)
            return ret(0)
        if op in (10,40):
            assert watch and cs(a)==(RUN if op==10 else ACTIVE)
            flags.discard(cs(a));return ret(0)
        if op==5:
            name=cs(a)
            if name=='/mnt/udisk':
                assert b==0o2140000 and ID in flags
                return ret(11)
            if name==RUN:
                assert watch and ACTIVE in flags and b==0o100301 and c==0o600
                flags.add(RUN)
                if case=='stop-race':flags.add(STOP)
                return ret(13)
            if name=='/dev/fb0':
                assert not watch and b==0
                return ret(3)
            if name=='/proc/meminfo':return ret(9)
            if name=='/tmp/dsomod-wave.lock':
                assert direct and b==0o2100102
                return ret(11)
            raise AssertionError((case,'open',name))
        if op==322:
            name=cs(b)
            assert a==11 and name in sizes
            if c==0o2100000:
                if name not in data:return ret(-2)
                fds[12]=name;return ret(12)
            assert not watch
            slots.append(name)
            assert (name,c) in [('SCOPEAIR.BIN',0o100002),('AIRCTRL.BIN',0o300000)]
            return ret(4 if name=='SCOPEAIR.BIN' else 5)
        if op==100:
            assert a in (4,5,11)
            u.mem_write(b,le(0xef53 if case=='not-fat' else 0x4d44));return ret(0)
        if op==19:
            if a==12:return ret(sizes[fds[12]] if c==2 else 0)
            if a==5:return ret(4096 if c==2 else 0)
            assert a==4;pos=(768512 if c==2 else 0)+b
            return ret(pos)
        if op==6:
            assert a in (6,7,9,10,11,12,13)
            fds.pop(a,None);return ret(0)
        if op==3:
            if a==12:
                block=data[fds[12]][:c]
            elif a==4:
                block=bytes(out[pos:pos+c]);pos+=c
            elif a==5:
                assert c==512 and not b%4096
                block=setter(OLD)
                if frames:
                    if case=='new-command':block=setter(sid)
                    if (direct or case in ('long-record','short-record','failed-toast','pending-toast')) and len(pages)*524288<len(rec):
                        block=wire_control(sid,len(frames),u32(frames[-1],16),16 if direct else 4,len(pages)+1)[:512]
            elif a==6:block=bytes(pipe[:c]);del pipe[:c]
            elif a==9:block=b'MemAvailable:    36000 kB\n'
            elif a==10:block=bytes(replies[:c]);del replies[:c]
            else:raise AssertionError((case,'read',a))
            if block:u.mem_write(b,block)
            return ret(len(block))
        if op==2:
            assert not snap
            snap=(u.context_save(),bytes(u.mem_read(base,0x20000)))
            return ret(0)
        if op==11:
            args=[]
            for i in range(6):
                p=u32(u.mem_read(b+4*i,4),0)
                if not p:break
                args.append(cs(p))
            pid=52
            if watch:
                assert cs(a)=='/usr/bin/scopeair' and args==['scopeair','--auto-source',SLOT]
                assert ACTIVE in flags and RUN in flags and ID in flags and STOP not in flags
                starts.append(tick)
            else:
                assert cs(a)=='/usr/bin/dsomod'
                if args==['dsomod','scpi','*IDN?']:
                    ids.append(args)
                    pipe=bytearray(b'Hantek,DSO2D15,sim,3.0.1(250418.00)\n')
                elif args==['dsomod','wave','-']:
                    pipe=bytearray(rec)
                else:
                    assert args==['dsomod','toast','Remote capture - display may pause']
                    notices.append(args);pid=53
            u.context_restore(snap[0]);u.mem_write(base,snap[1]);snap=None
            return ret(pid)
        if op==114:
            assert u.reg_read(R3)==0
            if a==53:
                assert c==1
                if case=='pending-toast':return ret(0)
                rc=127 if case=='failed-toast' else 0
            else:
                assert a==52 and c==0
                rc={'not-ready':12,'display':2,'uncertain':14,'replug':13,'stop-replug':13}.get(case,0)
                if case=='slow' and len(starts)<3:rc=12
            u.mem_write(b,le(rc<<8));return ret(a)
        assert not watch,(case,op)
        if op==54:
            assert a==3
            fields=[800,480,800,480,0,0,16,0,11,5,0,5,6,0,0,5,0] if b==0x4600 else [0]*5+[768000,0,0,2,0,0,1600]
            u.mem_write(c,b''.join(map(le,fields)));return ret(0)
        if op==192:
            loc=0x800000 if c==1 else 0x2000000
            u.mem_map(loc,(b+4095)&~4095);return ret(loc)
        if op==91:
            assert a==0x2000000;u.mem_unmap(a,(b+4095)&~4095);return ret(0)
        if op==55:return ret(0)
        if op==20:return ret(54)
        if op==78:u.mem_write(a,le(100000)+le(1211));return ret(0)
        if op==263:u.mem_write(b,le(400+tick)+le(0));return ret(0)
        if op==359:u.mem_write(a,le(6)+le(7));return ret(0)
        if op==63:return ret(1)
        if op==97:return ret(0)
        if op==143:
            assert direct and (a,b)==(11,6)
            return ret(0)
        if op==281:return ret(10)
        if op==283:return ret(0)
        if op==289:
            calls.append(bytes(u.mem_read(b,c)))
            if direct and calls[-1]==b'PRIVate:WAVeform:DATA:ALL?\n':
                offset=(len(calls)-2)*4000
                chunk=rec[:20]+b'%09d'%offset+rec[29:128]+rec[128+offset:128+offset+4000]
                assert len(chunk)==4128
                replies.extend(le(len(chunk))+chunk)
            replies.extend(le(0));return ret(c)
        if op==168:
            if u32(u.mem_read(a,4),0)==6:
                assert c==0 and pipe
                u.mem_write(a+6,b'\x01\x00');return ret(1)
            assert u32(u.mem_read(a,4),0)==10 and replies
            u.mem_write(a+6,b'\x01\x00');return ret(1)
        if op==4:
            if a==1:return ret(c)
            assert a==4
            out[pos:pos+c]=u.mem_read(b,c)
            if pos==0:
                size=u32(out,20);kind=struct.unpack_from('<H',out,10)[0]
                assert zlib.crc32(out[:60]+out[512:512+size])==u32(out,60)
                if kind==4:pages.append(bytes(out[512:512+size]))
                elif kind==5:assert case=='new-command'
                else:
                    assert kind==6 and u32(out,28)==0x53410601
                    assert u32(out,36) not in (0,OLD)
                    sid=u32(out,36)
                    frames.append(bytes(out[:512]))
                    if case=='safe-live':flags.add('/tmp/dsomod-safeboot')
                    if case=='stop-live':flags.add(STOP)
            pos+=c;return ret(c)
        raise AssertionError((case,op,a,b,c))
    u.hook_add(UC_HOOK_INTR,hook)
    u.emu_start(entry,0,timeout=20000000)
    if watch:
        assert outcome==[0] and not slots and not calls and not ids and not notices and not fds
        desired={'normal':1,'not-ready':5,'display':5,'uncertain':1,'slow':3,'replug':2,'stop-replug':1}.get(case,0)
        assert len(starts)==desired,(case,starts)
        if case=='replug':assert starts[1]>=16
        if case=='slow':assert starts[0]>=10
        if case!='stop-race':assert RUN not in flags
        return
    if case in ('bad-id','wrong-slot','not-fat','newline',STOP,*BLOCKED):
        assert outcome==[15] and not slots and not calls and not ids and not notices
        return
    assert outcome==[0] and slots==['SCOPEAIR.BIN','AIRCTRL.BIN'] and len(ids)==1,(case,outcome,slots)
    assert len(frames)==(1 if case in ('safe-live','stop-live') else 3)
    if direct:assert calls==[b'#REC\n']+[b'PRIVate:WAVeform:DATA:ALL?\n']*((len(rec)-128)//4000)
    else:assert calls==([b':DDS:SWITch OFF\n'] if case=='new-command' else []),(case,calls)
    assert len(notices)==int(case in ('long-direct','long-record','failed-toast','pending-toast'))
    if (direct or case in ('long-record','short-record','failed-toast','pending-toast')):
        assert b''.join(pages)==rec
    else:assert not pages

if __name__=='__main__':
    if not __debug__ or len(sys.argv)!=2 or not re.fullmatch(rb'[0-9a-f]{32}',MARK):
        raise SystemExit('Use python -B tools/build_scope.py --self-test')
    tests=['normal','ordinary','missing','slow','not-ready','display','uncertain','replug','stop-replug',
           'stop-race','bad-id','short-ctrl','truncated','newline','missing-ctrl','wrong-slot','ctrl-magic',
           'short-slot','not-fat','no-bind',STOP,ACTIVE,*BLOCKED]
    for test in tests:trial(test)
    print('PASS:',len(tests),'ARM watcher scenarios, pairing, safety markers, bounded retries, F5 and replug')
    auto=['bad-id','wrong-slot','not-fat','newline',STOP,*BLOCKED,'safe-live','stop-live','stale','new-command',
          'long-record','short-record','failed-toast','pending-toast','long-direct','short-direct']
    for test in auto:trial(test,False)
    print('PASS:',len(auto),'ARM auto-source scenarios, no stale output, one fresh mock command, asynchronous notice, exact wave data')
