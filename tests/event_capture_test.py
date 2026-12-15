"""Offline event capture regression. No real device, saved captures or network needed."""
import contextlib
import io
import json
from pathlib import Path
import struct
import sys
import tempfile
from unittest.mock import patch
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'examples'))
import event_capture as ec


def wave(channels=(1, 2), which=2, values=(), first=1999, points=4000):
    n = len(channels) * points
    b = bytearray(128 + n)
    b[:29] = f'#9{n+128:09d}{n:09d}000000000'.encode()
    struct.pack_into('<Qhh', b, 31, 10000, 0, 0)
    b[47:61] = b'5.0e-011.0e+00'
    b[75:79] = {1: b'1000', 2: b'0100'}.get(channels[0], b'') if len(channels) == 1 else b'1100'
    b[79:88] = b'125000000'
    for i, value in enumerate(values, first):
        block, offset = divmod(i, 2000)
        b[128 + (block * len(channels) + channels.index(which)) * 2000 + offset] = value & 255
    return bytes(b)


def display(sid):
    b = bytearray(512 + 800 * 480 * 2)
    struct.pack_into('<8sHHHHII', b, 0, b'SCOPEAIR', 1, 1, 800, 480, 51, len(b)-512)
    struct.pack_into('<I', b, 36, sid)
    struct.pack_into('<I', b, 60, zlib.crc32(b[:60] + b[512:]))
    return bytes(b)


class OfflineScope(ec.Scope):
    """Use the real public API and CRC checks. Only the HTTP transport is replaced."""
    def __init__(self, raw):
        from scopeair import LOOPBACK
        super().__init__(host=LOOPBACK)
        self.raw, self.sent = raw, []

    def _request(self, path, body=None, headers=None):
        if path == '/control' and body is None:
            state = dict(enabled=1, io=1, ticket=11, pending=0, frame=51, ack=len(self.sent), session=7)
            return 200, json.dumps(state).encode(), 0
        if path.startswith('/watch?') and body is None:
            frame = display(7)
            self._view = dict(control={}, frameAge=13, seq=51, kind=1,
                              check=struct.unpack_from('<I', frame, 60)[0])
            return 200, frame, 0
        assert path.startswith('/io?') and body is not None
        self.sent.append(body)
        if len(self.sent) == 1:
            assert body == b':AIR:WAVE?'
            replies = [self.raw]
        else:
            assert len(self.sent) == 2 and body == '\n'.join(ec.QUERIES).encode()
            replies = [b'1'] * len(ec.QUERIES)
        data = b'SA06' + struct.pack('<I', len(replies))
        data += b''.join(struct.pack('<I', len(v)) + v for v in replies)
        packet = bytearray(512) + data
        struct.pack_into('<8sHHHH12I', packet, 0, b'SCOPEAIR', 1, 5, 0, 0, 52, len(data), 34, 0,
                         0, 7, len(self.sent), 1, 15, len(replies), len(data), 0)
        struct.pack_into('<I', packet, 60, zlib.crc32(data, zlib.crc32(packet[:60])))
        return 200, bytes(packet), 0


class Fake:
    def __init__(self, records, fault=''):
        self.records, self.fault, self.calls = iter(records), fault, []

    def capture(self):
        self.calls.append('wave')
        self.last = {'session': 8 if self.fault == 'changed' and len(self.calls) > 1 else 7,
                     'id': 1 if self.fault == 'repeated' else len(self.calls)}
        if self.fault == 'disconnect':
            raise ec.InstrumentError('connection lost')
        return next(self.records)

    def watch(self):
        self.calls.append('screen')
        if self.fault == 'stop':
            raise KeyboardInterrupt
        return {'frameAge': 5000 if self.fault == 'old' else 32}, display(8 if self.fault == 'sid' else 7)

    def batch(self, *commands):
        self.calls.append('settings')
        assert commands == ec.QUERIES and len(commands) <= 12
        assert all(q.endswith('?') and ';' not in q and ' ' not in q for q in commands)
        self.last = {'session': 8 if self.fault == 'settings' else 7, 'id': len(self.calls)}
        return [b'' if self.fault == 'empty' else b'1\n'] * len(commands)


def reject(fn, errors=(ec.InstrumentError, ValueError, OSError)):
    try:
        fn()
    except errors:
        return
    raise AssertionError('expected rejection')


def tests(root):
    quiet = wave()
    hit = wave(values=[127] * 3)
    assert ec.detect(hit, 1, None, 3) is None
    assert ec.detect(wave(values=[127, -128, 127]), 2, None, 3) is None
    assert ec.detect(wave(values=[25, -25]), 2, [-1, 1], None) is None
    negative = wave((2,), values=[-128, -128], first=39998, points=40000)
    assert ec.detect(negative, 2, None, 2)['first_index'] == 39998
    assert ec.detect(negative, 2, [-4, 4], None)['volts'] == -5.12
    reject(lambda: ec.detect(negative, 1, None, 2))
    print('PASS: signed code, same-rail run crossing a 2000-point block, 40k mono and voltage boundary')

    no = Fake([quiet] * 2)
    assert ec.run(no, root, 2, 2, rail_run=3) is None
    assert no.calls == ['wave'] * 2 and not any(root.iterdir())
    c = Fake([quiet, hit, hit])
    dest = ec.run(c, root, 3, 2, rail_run=3)
    assert c.calls == ['wave', 'wave', 'screen', 'settings']
    assert (dest / 'wave.bin').read_bytes() == hit
    data = (dest / 'screen.png').read_bytes()
    assert data.startswith(b'\x89PNG\r\n\x1a\n') and struct.unpack_from('>II', data, 16) == (800, 480)
    j = json.loads((dest / 'event.json').read_bytes())
    assert j['complete'] and j['attempt'] == 2 and j['limit'] == 3
    assert j['match']['first_index'] == 1999 and j['match']['matched_index'] == 2001
    assert list(j['settings']) == list(ec.QUERIES)
    assert [v['item'] for v in j['receipts']] == ['wave.bin', 'screen.png', 'settings']
    assert j['receipts'][1]['frame_age_ms'] == 32
    times = [v['elapsed_ns'] for v in j['receipts']]
    assert times == sorted(times) and 'session' not in str(j)
    assert sum(p.stat().st_size for p in dest.iterdir()) <= ec.MAX_BYTES
    print('PASS: finite no-hit run, first hit only, PNG dimensions, exact raw record and ordered UTC receipts')

    api = OfflineScope(hit)
    dest = ec.run(api, root, 1, 2, outside_v=(-1, 1))
    assert len(api.sent) == 2 and (dest / 'wave.bin').read_bytes() == hit
    assert json.loads((dest / 'event.json').read_bytes())['complete']
    print('PASS: real Scope.capture/watch/batch and screen CRC, only fixed read queries in simulated transport')

    for fault in ('changed', 'repeated', 'disconnect', 'invalid'):
        c = Fake([b'bad'] if fault == 'invalid' else [quiet, hit], fault)
        reject(lambda: ec.run(c, root, 2, 2, rail_run=3))
        assert c.calls == ['wave'] * (2 if fault in ('changed', 'repeated') else 1)
    for fault in ('old', 'sid', 'settings', 'empty', 'stop', 'size'):
        before = set(root.iterdir())
        c = Fake([hit], fault)
        with patch.object(ec, 'MAX_BYTES', 18000 if fault == 'size' else ec.MAX_BYTES):
            reject(lambda: ec.run(c, root, 2, 2, outside_v=(-1, 1)),
                   (KeyboardInterrupt,) if fault == 'stop' else (ec.InstrumentError, ValueError))
        folder, = set(root.iterdir()) - before
        assert (folder / 'wave.bin').read_bytes() == hit
        meta = json.loads((folder / 'event.json').read_bytes())
        assert not meta['complete'] and 'context_error' in meta and 'settings' not in meta
        assert c.calls == ['wave', 'screen'] + (['settings'] if fault in ('settings', 'empty') else [])
    print('PASS: bad input, duplicate, session change, stale screen, settings failure, interrupt and quota; no retry')

    c = Fake([])
    with patch.object(Path, 'lstat', side_effect=AssertionError('unexpected I/O')):
        for path in ['relative', '//invalid/share', root / '..' / 'other']:
            reject(lambda: ec.run(c, path, 1, 1, rail_run=2))
        if ec.os.name == 'nt':
            with patch.object(ec.ctypes.windll.kernel32, 'QueryDosDeviceW', return_value=0):
                reject(lambda: ec.run(c, root, 1, 1, rail_run=2))
    for rule in ({}, {'rail_run': 1}, {'outside_v': (1, -1)}, {'outside_v': (-1, float('inf'))},
                 {'outside_v': (-1, 1), 'rail_run': 3}):
        reject(lambda: ec.run(c, root, 2, 1, **rule))
    for n in (0, 101):
        reject(lambda: ec.run(c, root, n, 1, rail_run=2))
    with contextlib.redirect_stderr(io.StringIO()), patch.object(ec, 'Scope', side_effect=AssertionError):
        reject(lambda: ec.main([]), (SystemExit,))
    assert not c.calls
    print('PASS: output path and mapped drive guards, explicit CLI, condition and attempts checked before acquisition')


if __name__ == '__main__':
    top = ROOT / 'temp'
    top.mkdir(exist_ok=True)
    with patch('socket.socket', side_effect=AssertionError('network forbidden')), \
         patch('socket.getaddrinfo', side_effect=AssertionError('DNS forbidden')), \
         tempfile.TemporaryDirectory(prefix='events-', dir=top) as work:
        tests(Path(work))
