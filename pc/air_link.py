"""Byte-for-byte SCPI transport shape used by the old pc-usbtmc/dso_link.py reader.
Replace 'from dso_link import instrument' with 'from air_link import instrument'.
A query returns bytes. The rear USBTMC framing is intentionally not exposed over the air.
"""
from __future__ import annotations
from contextlib import contextmanager
import re
from scopeair import Scope, InstrumentError
WAVE=':WAVeform:DATA:ALL?'
ALLOWED={'*IDN?',':ACQuire:POINts?',':ACQuire:SRATe?',':TIMebase:SCALe?',':SYSTem:LOCKed?',WAVE}|{
    f':CHANnel{i}:{k}?' for i in (1,2) for k in ('SCALe','OFFSet','PROBe','DISPlay')}
class Link:
    def __init__(self,driver):
        self.driver=driver
        self.version=self.identify()
    def identify(self):
        fields=self.query('*IDN?').strip(b'\0 \r\n').decode('ascii','replace').split(',')
        if len(fields)<4 or fields[1].strip().upper()!='DSO2D15':
            raise InstrumentError('unexpected scope model')
        version=fields[3].strip()
        if not re.fullmatch(r'[0-9.a-zA-Z() _+-]{1,50}',version):
            raise InstrumentError('invalid version field')
        return version
    def query(self,cmd):
        if cmd not in ALLOWED:raise ValueError('use Scope for the full control interface')
        return self.driver.query_bytes(cmd)
@contextmanager
def instrument(driver=None):
    """Read-only listener. The live driver remains available separately."""
    yield Link(Scope() if driver is None else driver)
