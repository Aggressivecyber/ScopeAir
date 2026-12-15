"""Read a dsomod Quick Fetch record from the ScopeAir web UI. No third-party packages."""
from pathlib import Path
import argparse,csv,json,math,re,struct
LIMIT=8_000_128
def positive(field):
    s=field.strip(b'\0 ')
    if not re.fullmatch(rb'[+]?[0-9]+(?:\.[0-9]*)?(?:[eE][-+]?[0-9]+)?',s):
        raise ValueError("invalid numerical field")
    n=float(s)
    if not math.isfinite(n) or n<=0:raise ValueError("invalid scale or rate")
    return n
def decode(buf):
    if not 2128<=len(buf)<=LIMIT or not re.fullmatch(rb'#9[0-9]{27}',buf[:29]):
        raise ValueError("not a DSO2D15 Quick Fetch record")
    if int(buf[11:20])!=len(buf)-128 or int(buf[20:29])!=0 or not 128<=int(buf[2:11])<=len(buf):
        raise ValueError("partial or inconsistent record")
    if buf[75:79] not in (b'1000',b'0100',b'1100'):raise ValueError('invalid channel mask')
    channels=[ch for ch in (1,2) if buf[74+ch]==49]
    stride=2000*len(channels)
    if (len(buf)-128)%stride:raise ValueError('unpaired or incomplete channel blocks')
    rate=positive(buf[79:88]);samples=(len(buf)-128)//len(channels)
    result=dict(sample_rate_Hz=rate,points_per_channel=samples,time_per_div_ps=struct.unpack_from('<Q',buf,31)[0],
                time_origin='first recorded sample',channels=[])
    for n in channels:
        base=47+7*(n-1)
        result['channels'].append(dict(channel=n,offset_counts=struct.unpack_from('<h',buf,39+2*(n-1))[0],volts_per_div=positive(buf[base:base+7])))
    return result
def rows(buf,meta):
    entries=meta['channels'];channels=len(entries);rate=meta['sample_rate_Hz']
    yield ['time_s']+[x for e in entries for x in ('CH%d_code'%e['channel'],'CH%d_V'%e['channel'])]
    codes=memoryview(buf)[128:].cast('b')
    tables=[[(str(k),format((k-e['offset_counts'])*e['volts_per_div']/25,'.10g')) for k in range(-128,128)] for e in entries]
    for i in range(meta['points_per_channel']):
        block,within=divmod(i,2000);k=block*2000*channels+within
        output=[format(i/rate,'.14g')]
        for ch in range(channels):output.extend(tables[ch][codes[k+2000*ch]+128])
        yield output
def export(src,dst=None,*,record=None,allow_partial=False):
    if record is None:
        if src.is_dir():raise ValueError('日志目录请加 --record 序号')
        size=src.stat().st_size
        if size>LIMIT:raise ValueError("record is too large")
        with src.open('rb') as f:buf=f.read(LIMIT+1)
    else:
        import sys
        sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'pc'))
        from stream import read_stream
        if not src.is_dir() or not 1<=record<=100000:raise ValueError('请选择日志目录和有效序号')
        buf=None
        for entry,raw in read_stream(src,allow_partial=allow_partial):
            if entry['number']==record:buf=raw
        if buf is None:raise ValueError('这条波形不存在或没有完整保存')
    meta=decode(buf)
    if dst:
        if dst.resolve()!=dst.absolute():raise ValueError('CSV 目标路径不能经过链接')
        if dst.exists():raise FileExistsError("will not replace "+str(dst))
        with dst.open('x',newline='',encoding='ascii') as f:csv.writer(f).writerows(rows(buf,meta))
    return meta
def cli():
    p=argparse.ArgumentParser(description='ScopeAir 原始波形转 CSV。时间从记录首点算起。')
    p.add_argument('file',type=Path);p.add_argument('-o','--output',type=Path)
    p.add_argument('--info',action='store_true')
    p.add_argument('--record',type=int,help='从日志文件夹选择第几条波形，从 1 开始')
    p.add_argument('--allow-partial',action='store_true',help='允许读取中断日志中已完整校验的部分')
    a=p.parse_args();src=a.file.resolve()
    if a.allow_partial and a.record is None:p.error('--allow-partial 仅配合 --record')
    dst=None
    if not a.info:
        if a.output:dst=a.output.absolute()
        elif a.record is not None:dst=src/('record-%06d.csv'%a.record)
        else:dst=src.with_suffix('.csv')
    meta=export(src,dst,record=a.record,allow_partial=a.allow_partial)
    print(json.dumps(meta,indent=2))
    if dst:print(dst)
if __name__=='__main__':cli()
