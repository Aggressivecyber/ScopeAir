"""Settings restoration must never resend a write or widen the allowed fields."""
import tempfile,json,sys
from pathlib import Path
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'pc'))
from scope_setup import plan,snapshot,validate,operate,LIMITS,SETS,KEYS
from scopeair import InstrumentError
base={k:'1' for k in LIMITS}
base.update({k:v[0] for k,v in SETS.items()})
base.update({':TIM:SCAL':'.0002',':CHAN1:DISP':'1',':CHAN2:DISP':'1',':CHAN2:SCAL':'0.5'})
def reject(fn):
    try:fn()
    except (ValueError,InstrumentError):return
    raise AssertionError('accepted a bad preset')
class C:
    def __init__(self,mode):
        self.writes=[];self.mode=mode;self.values=dict(base)
        self.last={'session':41}
    def control(self):return dict(session=41,source=self.mode=='output',enabled=True,pending=0)
    def write_verify(self,cmd,query):
        header,v=cmd.split(' ')
        assert query==header+'?' and header in KEYS and not header.endswith(':PROB')
        self.writes.append(cmd)
        if self.mode=='lost':raise InstrumentError('link down')
        if self.mode=='mismatch':return self.values[header]
        self.values[header]=v
        return v
def simulate(path):
    goal=base.copy()
    goal.update({':CHAN2:DISP':'0',':TRIG:EDGE:SLOP':'FALLING',':TIM:SCAL':'0.0005'})
    setup=path/'settings.json'
    setup.write_text(json.dumps(snapshot(goal)))
    for mode in ('ok','lost','mismatch','output'):
        c=C(mode)
        dest=path/mode;dest.mkdir()
        with patch('scope_setup.identity',return_value=41),patch('scope_setup.current',side_effect=lambda c,_:dict(c.values)):
            result=operate(c,'compare',setup,dest)
            assert not c.writes and len(result['changes'])==3
            if mode!='ok':
                reject(lambda:operate(c,'apply',setup,dest))
                assert len(c.writes)==(0 if mode=='output' else 1)
                assert not json.loads((dest/'apply.json').read_text())['complete']
            else:
                result=operate(c,'apply',setup,dest)
                assert len(result['actions'])==3 and result['complete'] and not result['remaining']
                assert c.values==goal and (dest/'before.json').is_file()
                assert not operate(c,'apply',setup,dest)['actions'] and len(c.writes)==3
    for bad in ({':DDS:FREQ':'1000'},{':CHAN2:SCAL':'nan'},{':TIM:SCAL':'1 2'},{':CHAN1:COUP':'X'},{':CHAN1:DISP':'0'},{':CHAN2:PROB':'100'}):
        reject(lambda:plan(base,dict(base,**bad)))
    print('PASS: PC settings, ordered save, compare, limited restore, readback, linked changes and stop on lost or unconfirmed writes')
if __name__=='__main__':
    (ROOT/'temp').mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT/'temp') as d:simulate(Path(d))
