"""As each complete page arrives, keep a readable prefix under its temporary name."""
from __future__ import annotations
import hashlib,time
from pathlib import Path
from stream import note,stamp
from export_wave import decode
from scopeair import InstrumentError

def check_prefix(path,info):
    """Read only the prefix recorded by the last committed journal entry."""
    if not info['pages']:raise ValueError('no page saved')
    size=info['received']
    if not 2128<=size<=info['total']<=8000128:raise ValueError('invalid prefix size')
    with Path(path).open('rb') as f:buf=f.read(size)
    if len(buf)!=size:raise ValueError('incomplete prefix on disk')
    offset=0
    for p in info['pages']:
        n=p['size']
        if not 1<=n<=524288 or p['offset']!=offset or hashlib.sha256(buf[offset:offset+n]).hexdigest()!=p['sha256']:
            raise ValueError('page integrity mismatch')
        offset+=n
    if offset!=size:raise ValueError('bad prefix length')
    return buf

def acquire(c,folder,progress=None,*,direct=False):
    folder=Path(folder)
    if folder.resolve()!=folder.absolute() or not folder.is_dir() or any(folder.iterdir()):
        raise ValueError('new empty recording directory without path redirection required')
    partial=folder/'wave-001.part';dest=folder/'wave-001.bin';meta=folder/'progress.json'
    st={'complete':False,'started_utc':stamp(),'direct':direct,'pages':[],'received':0,'total':0,
        'note':'Provisional data before complete=true. Points count only complete 2000-point channel groups.'}
    note(st,meta)
    start=time.monotonic()
    try:
        with partial.open('xb') as fp:
            def append(offset,total,buf):
                if offset==0:
                    st['total']=total
                    st['channel_mask']=buf[75:79].decode('ascii')
                    if st['channel_mask'] not in ('1000','0100','1100'):raise InstrumentError('unknown channel mask')
                if offset!=st['received'] or st['total']!=total or len(buf)!=min(524288,total-offset):
                    raise InstrumentError('out-of-order page')
                if fp.write(buf)!=len(buf):raise OSError('short page write')
                fp.flush()
                st['pages'].append(dict(offset=offset,size=len(buf),sha256=hashlib.sha256(buf).hexdigest(),
                                         elapsed_s=round(time.monotonic()-start,4)))
                st['received']+=len(buf)
                st['usable_points_per_channel']=((st['received']-128)//(2000*st['channel_mask'].count('1')))*2000
                note(st,meta)
            wave=c.record(progress,direct=direct,on_page=append)
        if st['total']!=len(wave) or st['received']!=len(wave) or check_prefix(partial,st)!=wave:
            raise InstrumentError('incomplete page collection')
        info=decode(wave)
        entry={'file':dest.name,'bytes':len(wave),'sha256':hashlib.sha256(wave).hexdigest(),'settings':info}
        answer={'transport':{k:v for k,v in c.last.items() if k not in ('ticket','session','boot')},'records':[entry]}
        if dest.exists():raise FileExistsError(dest)
        partial.rename(dest)
        note(answer,folder/'capture.json')
        st.update(complete=True,sha256=entry['sha256'])
        return answer
    except BaseException as exc:
        st['error']=type(exc).__name__
        raise
    finally:
        st['end_utc']=stamp();note(st,meta)
