"""Generate a per-instrument, non-secret identity shared by both builds."""
import argparse
import ipaddress
from pathlib import Path
import secrets
import re

ROOT=Path(__file__).resolve().parents[1]

def config(gateway,host,name,token):
    gw=ipaddress.IPv4Address(gateway)
    network=ipaddress.ip_network(f'{gw}/24',strict=False)
    if not any(network.subnet_of(ipaddress.ip_network(n)) for n in ('10.0.0.0/8','172.16.0.0/12','192.168.0.0/16')):
        raise ValueError('choose a private IPv4 /24')
    if gw not in network.hosts():raise ValueError('gateway must be a usable address')
    if not re.fullmatch(r'[a-z][a-z0-9-]{0,29}[a-z0-9]',name):
        raise ValueError('use a DNS label with 2–31 characters')
    if not re.fullmatch(r'[0-9a-f]{32}',token):raise ValueError('invalid identity')
    a,b,c,router=gw.packed
    last=0
    if host!='dhcp':
        ip=ipaddress.IPv4Address(host)
        if ip not in network.hosts() or ip==gw:raise ValueError('choose a spare host address on the same /24')
        last=ip.packed[3]
    return (f'#pragma once\n'
            f'// Board identity, no Wi-Fi passwords. Generated locally by configure.py\n'
            f'#define SCOPE_ID "{token}"\n'
            f'#define SCOPE_NET_A {a}\n#define SCOPE_NET_B {b}\n#define SCOPE_NET_C {c}\n'
            f'#define SCOPE_GATEWAY {router}\n#define SCOPE_HOST {last}\n#define SCOPE_NAME "{name}"\n')

def main():
    p=argparse.ArgumentParser(description='Create private/site.h. Keep the same file for both ends and the optional PC client.')
    p.add_argument('--gateway',required=True,help='IPv4 gateway of your trusted /24')
    p.add_argument('--host',default='dhcp',help='dhcp or a reserved unused address outside the address pool')
    p.add_argument('--name',default='scopeair',help='hostname without .local')
    args=p.parse_args()
    out=ROOT/'private/site.h'
    if out.exists():p.error('private/site.h already exists. Preserve your identity. Edit network fields there if needed.')
    try:body=config(args.gateway,args.host,args.name,secrets.token_hex(16))
    except ValueError as exc:p.error(str(exc))
    out.parent.mkdir(exist_ok=True,parents=True)
    with out.open('x',encoding='ascii',newline='\n') as f:f.write(body)
    print('Created private/site.h. Build both ends from the same file.')
    print('LAN hostname',args.name+'.local','address',args.host)

if __name__=='__main__':main()
