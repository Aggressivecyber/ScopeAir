"""One-time USB setup for the ScopeAir station. No CLI password, files or echoes."""
from __future__ import annotations
import argparse
from pathlib import Path
import re
import time
import sys
import threading
import queue

ROOT=Path(__file__).resolve().parents[1]

def board_tag():
    data=(ROOT/'private/site.h').read_text(encoding='utf-8-sig')
    matches=re.findall(r'(?m)^#define SCOPE_ID "([0-9a-f]{32})"\s*$',data)
    if len(matches)!=1:raise ValueError('missing board identity')
    return matches[0]

def command(name,pwd):
    ssid=name.encode('utf8')
    key=pwd.encode('utf8')
    if not 1<=len(ssid)<=32 or not 8<=len(key)<=63 or any(b<32 or b==127 for b in ssid+key):
        raise ValueError('请检查 Wi-Fi 名称和密码长度，密码长度为 8–63 字节。')
    return bytearray(b'SA8 SET '+ssid.hex().encode('ascii')+b' '+key.hex().encode('ascii')+b'\n')

def open_port(port):
    import serial
    from serial.tools.list_ports import comports
    candidates=[p for p in comports() if p.device==port]
    if len(candidates)!=1:raise OSError('serial port unavailable')
    dev=serial.Serial(port=None,baudrate=115200,timeout=.22,write_timeout=1)
    dev.dtr=False;dev.rts=False;dev.port=port
    dev.open()
    return dev

def read_state(dev,expected,window=4):
    end=time.monotonic()+window
    query=0
    while time.monotonic()<end:
        if time.monotonic()>=query:
            dev.write(b'SA8 INFO\n')
            query=time.monotonic()+.75
        line=dev.readline(256)
        if not line.startswith(b'LAN STATE '):continue
        fields=dict(re.findall(r'\b([a-z]+)=([-.0-9a-z]+)',line.decode('ascii','ignore')))
        if fields.get('device')!=expected or fields.get('version')!='0.8.0-lan':
            raise ValueError('串口设备或固件版本不符合，未继续。')
        return fields
    raise TimeoutError('没有收到板子的版本和设备编号。')

def join(port,ssid,password,notify):
    expected=board_tag()
    with open_port(port) as dev:
        read_state(dev,expected,9)
        wire=command(ssid,password)
        password=''
        try:
            dev.reset_input_buffer()
            if dev.write(wire)!=len(wire):raise OSError('serial only wrote a partial line')
            dev.flush()
        finally:wire[:]=bytes(len(wire))
        # An old READY line must not count as the new configuration.
        limit=time.monotonic()+4
        while time.monotonic()<limit:
            line=dev.readline(256).strip()
            if line==b'LAN ACCEPTED':break
            if line==b'LAN INVALID':raise ValueError('板子拒绝此网络配置。')
        else:raise TimeoutError()
        end=time.monotonic()+51
        while time.monotonic()<end:
            time.sleep(.65)
            try:state=read_state(dev,expected,1.45)
            except TimeoutError:continue
            if state.get('state')=='ready':
                if state.get('stored')!='1':raise ValueError('联网成功但未保存，请重新配网。')
                from ipaddress import IPv4Address
                return str(IPv4Address(state['ip']))
            if state.get('state')=='subnet':
                notify('网络的网段或网关与此版本不符，请核对。')
            else:notify('正在连接路由器，等待开发板确认…')
        raise ValueError('连接未成功，请核对 2.4 GHz 名称、密码和网段，再试一次。')

def gui(port,name):
    import tkinter as tk
    from tkinter import ttk
    q=queue.SimpleQueue()
    root=tk.Tk()
    root.title('ScopeAir  ·  一次性配网')
    root.resizable(False,False)
    frame=ttk.Frame(root,padding=(24,21,24,18))
    frame.grid()
    ttk.Label(frame,text='连接示波器到局域网',font=('Microsoft YaHei UI',15,'bold')).grid(column=0,row=0,columnspan=2,sticky='w')
    ttk.Label(frame,text=f'ESP32-S3   /   {port}   ·   通过 USB 写入，密码只保存在板子上').grid(column=0,row=1,columnspan=2,sticky='w',pady=(4,17))
    ttk.Label(frame,text='2.4 GHz Wi-Fi').grid(column=0,row=2,sticky='w',padx=(0,22))
    net=ttk.Entry(frame,width=35);net.grid(column=1,row=2,sticky='we',ipady=4)
    net.insert(0,name)
    ttk.Label(frame,text='Wi-Fi 密码').grid(column=0,row=3,sticky='w',padx=(0,22))
    key=ttk.Entry(frame,width=35,show='●',exportselection=False)
    key.grid(column=1,row=3,sticky='we',ipady=4,pady=10)
    busy=False
    text=tk.StringVar(value='只连接开发板的 COM 口。设置成功后会自动保存。')
    label=ttk.Label(frame,textvariable=text,wraplength=420,justify='left')
    label.grid(column=0,row=4,columnspan=2,sticky='w',pady=(4,14))
    def task(ssid,password):
        try:
            ip=join(port,ssid,password,lambda msg:q.put(('note',msg)))
            q.put(('done',ip))
        except ValueError as exc:q.put(('err',str(exc) if '密码' in str(exc) or '配置' in str(exc) or '版本' in str(exc) else '板子或局域网配置异常，请核对设备。'))
        except Exception:q.put(('err','无法核对开发板。请检查串口、固件和数据线。'))
    def enabled(value):
        nonlocal busy
        busy=not value
        for w in (key,net,button):w.config(state='normal' if value else 'disabled')
    def submit(*_):
        if busy:return
        ssid,password=net.get(),key.get()
        try:command(ssid,password)
        except ValueError as exc:text.set(str(exc));return
        key.delete(0,'end')
        enabled(False);text.set('正在核对开发板…')
        threading.Thread(target=task,args=(ssid,password),daemon=True).start()
    result=1
    def poll():
        nonlocal result
        while not q.empty():
            kind,msg=q.get()
            if kind=='done':
                text.set('连接成功，已保存。现在可访问 http://'+msg+'/')
                print('READY '+msg,flush=True)
                result=0;root.after(2800,root.destroy);return
            text.set(msg)
            if kind=='err':enabled(True);key.focus_set()
        root.after(120,poll)
    button=ttk.Button(frame,text='连接并保存',command=submit)
    button.grid(column=1,row=5,sticky='e',ipadx=14,ipady=5)
    root.bind('<Return>',submit)
    root.update_idletasks()
    root.geometry(f'+{max(0,(root.winfo_screenwidth()-root.winfo_width())//2)}+{max(0,(root.winfo_screenheight()-root.winfo_height())//2)}')
    root.attributes('-topmost',True)
    root.after(1800,lambda:root.attributes('-topmost',False))
    key.focus_set() if name else net.focus_set()
    poll();root.mainloop()
    return result

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--port',required=True)
    ap.add_argument('--ssid',default='')
    ap.add_argument('--info',action='store_true',help='check board identity and address only')
    a=ap.parse_args()
    if a.info:
        with open_port(a.port) as dev:
            fields=read_state(dev,board_tag(),8)
            print({k:fields.get(k) for k in ('state','ip','link','stored','mdns','rssi','conflict','attempts')})
        return 0
    return gui(a.port,a.ssid)
if __name__=='__main__':sys.exit(main())
