"""Bounded, single-reader acquisition logging. Device requests are never retried.
Local timestamps are receipt times. They cannot establish continuity of triggering.
"""
from __future__ import annotations
import csv, datetime as dt, hashlib, json, os, shutil, sys, time
from pathlib import Path
from scopeair import InstrumentError, MEASURE_NAMES, MEASURE_CHANNELS
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from export_wave import decode

def meter_columns():
    return [name+'_'+field for name in MEASURE_CHANNELS for field in MEASURE_NAMES]
def note(header,path):
    temp=path.with_suffix('.new')
    temp.write_text(json.dumps(header,ensure_ascii=False,indent=2,allow_nan=False)+'\n',encoding='utf-8')
    os.replace(temp,path)
def stamp():
    return dt.datetime.now(dt.timezone.utc).isoformat(timespec='milliseconds')
def readable(meta):
    return {k:meta[k] for k in ('id','scope_ms','elapsed_ms','commands','completed_ms') if k in meta}
def save_stream(c,dest,mode,n,group=1,interval_ms=0):
    """Separate streams for computed values and short records. No setup writes."""
    dest=Path(dest)
    if type(n)!=int or not 1<=n<=100000:raise ValueError('1..100000 records')
    if type(group)!=int or group not in (1,2,3,4):raise ValueError('group 1..4')
    if type(interval_ms)!=int or not 0<=interval_ms<=60000:raise ValueError('interval-ms 0..60000')
    if mode not in ('meter','wave') or (mode=='meter' and group!=1):raise ValueError('group is for wave only')
    if not dest.is_dir() or any(dest.iterdir()):raise ValueError('new empty output directory required')
    if dest.resolve()!=dest.absolute():raise ValueError('recording path must not be redirected')
    # Bound the whole request and keep 128 MiB free. No automatic file deletion.
    size=n*(5000 if mode=='meter' else (9000 if group>1 and n%group!=1 else 81500))
    if shutil.disk_usage(dest).free<size+134217728:raise OSError('insufficient space for the worst case')
    progress=dict(mode=mode,requested=n,group=group,interval_ms=interval_ms,started_utc=stamp(),
                  committed=0,complete=False,payload_bytes=0,requests=0,
                  timing='PC receipt UTC. Completion offsets, if present, are relative to one device batch. Not trigger times.')
    manifest=dest/'session.json'
    note(progress,manifest)
    start=time.monotonic()
    last_session=last_id=None
    outname='values.csv' if mode=='meter' else 'waves.bin'
    try:
        with (dest/'index.jsonl').open('x',encoding='utf-8') as idx, (dest/outname).open(
                'x' if mode=='meter' else 'xb',**({'newline':'','encoding':'utf-8-sig'} if mode=='meter' else {})) as fp:
            if mode=='meter':
                writer=csv.writer(fp)
                writer.writerow(['record','received_utc','request','scope_ms','elapsed_ms']+meter_columns())
            while progress['committed']<n:
                if progress['requests'] and interval_ms:time.sleep(interval_ms/1000)
                take=min(n-progress['committed'],group)
                if mode=='meter':
                    m=c.measure()
                    if m['state']!='values' or not any(any(v is not None for v in fields.values()) for fields in m['channels'].values()):
                        raise InstrumentError('没有有效测量值。先在面板上开启所需测量，并等数值稳定')
                    entries=[m]
                else:
                    entries=c.burst(take) if take>1 else [c.capture()]
                received=stamp()
                if len(entries)!=take:raise InstrumentError('incorrect batch size')
                info=c.last.copy()
                if last_session is not None and (info['session']!=last_session or info['id']<=last_id):
                    raise InstrumentError('instrument session changed. Stopping this recording.')
                last_session,last_id=info['session'],info['id']
                progress['requests']+=1
                batch=readable(info)
                # Validate the complete response before committing any record from the batch.
                if mode=='wave':headers=[decode(item) for item in entries]
                for i,item in enumerate(entries):
                    no=progress['committed']+1
                    record=dict(number=no,received_utc=received,request=info['id'],scope_ms=info['scope_ms'],
                                roundtrip_ms=info['elapsed_ms'],in_group=i+1)
                    if mode=='meter':
                        values=[item['channels'].get(ch,{}).get(field) for ch in MEASURE_CHANNELS for field in MEASURE_NAMES]
                        record['valid_values']=sum(v is not None for v in values)
                        writer.writerow([no,received,info['id'],info['scope_ms'],info['elapsed_ms']]+values)
                        progress['payload_bytes']+=info['payload_bytes']
                    else:
                        record.update(offset=fp.tell(),size=len(item),sha256=hashlib.sha256(item).hexdigest(),settings=headers[i])
                        if 'completed_ms' in batch:record['completed_ms_in_group']=batch['completed_ms'][i]
                        if fp.write(item)!=len(item):raise OSError('short write')
                        progress['payload_bytes']+=len(item)
                    fp.flush()
                    idx.write(json.dumps(record,separators=(',',':'),allow_nan=False)+'\n')
                    idx.flush()
                    progress['committed']=no
                if progress['requests']%64==0:note(progress,manifest)
        progress['complete']=True
    except BaseException as exc:
        progress['error']=type(exc).__name__
        raise
    finally:
        elapsed=time.monotonic()-start
        progress.update(ended_utc=stamp(),elapsed_s=round(elapsed,4),
                        records_per_s=round(progress['committed']/max(elapsed,1.e-9),3))
        note(progress,manifest)
    return progress
def read_stream(folder,*,allow_partial=False):
    """Yield (index-entry, raw wave). Reject missing, altered or trailing data.
    An interrupted recording may be read only by explicitly asking for its validated prefix.
    """
    path=Path(folder)
    state=json.loads((path/'session.json').read_text(encoding='utf8'))
    if state.get('mode')!='wave':raise ValueError('wave session required')
    if not state.get('complete') and not allow_partial:raise ValueError('incomplete session')
    count=0
    with (path/'waves.bin').open('rb') as f,(path/'index.jsonl').open('r',encoding='utf8') as idx:
        for line in idx:
            if not line.endswith('\n') and allow_partial and not state.get('complete'):break
            entry=json.loads(line)
            length=entry['size']
            if entry['number']!=count+1 or entry['offset']!=f.tell() or type(length)!=int or not 2128<=length<=80128:
                raise ValueError('invalid session index')
            data=f.read(length)
            if len(data)!=length or hashlib.sha256(data).hexdigest()!=entry['sha256'] or decode(data)!=entry['settings']:
                raise ValueError('invalid wave data')
            count+=1
            yield entry,data
        if state.get('complete') and (count!=state['committed'] or count!=state['requested'] or f.read(1)):
            raise ValueError('invalid final count or trailing bytes')
