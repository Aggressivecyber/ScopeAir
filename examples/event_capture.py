"""Finite foreground example. Record the first short waveform matching an explicit rule.
Reads may pause acquisition briefly. No setup writes, RUN/STOP, command retries or services.
"""
from __future__ import annotations

import argparse
import ctypes
import datetime as dt
import json
import math
import os
from pathlib import Path
import re
import shutil
import stat
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / 'pc'), str(ROOT / 'tools')]
from scopeair import Scope, InstrumentError, parse_wire
from screen import png
from export_wave import decode, rows

MAX_BYTES = 2 * 1024 * 1024
QUERIES = (':TIM:SCAL?', ':CHAN1:SCAL?', ':CHAN2:SCAL?', ':CHAN1:OFFS?', ':CHAN2:OFFS?',
           ':CHAN1:PROB?', ':CHAN2:PROB?', ':ACQ:SRAT?', ':ACQ:POIN?', ':RUN?',
           ':TRIG:EDGE:SOUR?', ':TRIG:EDGE:LEV?')


def local_directory(folder):
    """Require an existing absolute path. Reject links and Windows drive remapping."""
    path = Path(folder)
    if (not path.is_absolute() or path.as_posix().startswith('//') or '..' in path.parts):
        raise ValueError('请选择已存在的本地绝对目录')
    if os.name == 'nt':
        if not re.fullmatch(r'[A-Za-z]:', path.drive) or any(
                ':' in part or part.endswith((' ', '.')) for part in path.parts[1:]):
            raise ValueError('请使用普通本地路径')
        kernel = ctypes.windll.kernel32
        target = ctypes.create_unicode_buffer(4096)
        if (not kernel.QueryDosDeviceW(path.drive, target, len(target))
                or not re.fullmatch(r'\\Device\\HarddiskVolume\d+', target.value, re.I)
                or kernel.GetDriveTypeW(path.anchor) != 3):
            raise ValueError('需要本机固定磁盘')
    for item in (*reversed(path.parents), path):
        info = item.lstat()
        if (getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT
                or not stat.S_ISDIR(info.st_mode)):
            raise ValueError('目录不能经过链接或挂载点')
    if shutil.disk_usage(path).free < MAX_BYTES + 8 * 1024 * 1024:
        raise OSError('本地可用空间不足')
    return path


def detect(raw, channel, outside_v, rail_run):
    """Use the same signed codes, scaling and per-channel order as the CSV exporter."""
    meta = decode(raw)
    if meta['points_per_channel'] not in (4000, 40000) or int(raw[2:11]) <= 128:
        raise ValueError('需要完整的 4 k 或 40 k 短记录')
    samples = rows(raw, meta)
    header = next(samples)
    name = f'CH{channel}_code'
    if name not in header:
        raise ValueError('原始记录未包含指定通道')
    col = header.index(name)
    previous, count = None, 0
    for i, row in enumerate(samples):
        code, volts = int(row[col]), float(row[col+1])
        if not math.isfinite(volts):
            raise ValueError('无效的电压换算')
        if rail_run is not None:
            count = (count + 1 if previous == code else 1) if code in (-128, 127) else 0
            previous = code
            if count < rail_run:
                continue
        elif outside_v[0] <= volts <= outside_v[1]:
            continue
        return {'channel': channel, 'first_index': i + 1 - (rail_run or 1), 'matched_index': i,
                'code': code, 'volts': volts, 'outside_v': outside_v, 'rail_run': rail_run,
                'record_header': meta}
    return None


def run(scope, output, attempts, channel, *, outside_v=None, rail_run=None):
    if type(attempts) is not int or not 1 <= attempts <= 100 or channel not in (1, 2):
        raise ValueError('尝试次数为 1 至 100，通道为 1 或 2')
    if (outside_v is None) == (rail_run is None):
        raise ValueError('请明确选择一种异常条件')
    if outside_v is not None and (len(outside_v) != 2 or not all(map(math.isfinite, outside_v))
                                  or outside_v[0] >= outside_v[1]):
        raise ValueError('请输入有限的电压下限和上限，下限必须小于上限')
    if rail_run is not None and (type(rail_run) is not int or not 2 <= rail_run <= 4000):
        raise ValueError('连续同侧码端点数应为 2 至 4000')
    folder = local_directory(output)
    start = time.monotonic_ns()

    def receipt(item):
        return {'item': item, 'elapsed_ns': time.monotonic_ns() - start,
                'pc_utc': dt.datetime.now(dt.timezone.utc).isoformat(timespec='microseconds')}

    session, request = None, 0
    for attempt in range(1, attempts + 1):
        raw = scope.capture()
        arrived = receipt('wave.bin')
        if session is None:
            session = scope.last['session']
        if not session or scope.last['session'] != session or scope.last['id'] <= request:
            raise InstrumentError('会话已变化或回复重复，已停止')
        request = scope.last['id']
        match = detect(raw, channel, outside_v, rail_run)
        if match:
            break
    else:
        return None

    # Save the validated waveform first. Missing context must never cause another capture.
    prefix = dt.datetime.now(dt.timezone.utc).strftime('event-%Y%m%dT%H%M%SZ-')
    dest = Path(tempfile.mkdtemp(prefix=prefix, dir=local_directory(folder)))
    meta = {'attempt': attempt, 'limit': attempts, 'match': match, 'complete': False,
            'receipts': [arrived], 'timing': 'PC receipt order only. No common trigger or frame guaranteed.'}
    with (dest / 'wave.bin').open('xb') as fp:
        if fp.write(raw) != len(raw):
            raise OSError('原始波形写入不完整')
    used = len(raw)
    try:
        state, packet = scope.watch()
        picture = receipt('screen.png')
        if (not packet or not 0 <= state['frameAge'] <= 2200
                or parse_wire(packet)[0]['session'] != session):
            raise InstrumentError('画面缺失、过期或会话已变化')
        picture['frame_age_ms'] = state['frameAge']
        image = png(packet)
        if used + len(image) + 16384 > MAX_BYTES:
            raise ValueError('截图超过本次容量限制')
        with (dest / 'screen.png').open('xb') as fp:
            if fp.write(image) != len(image):
                raise OSError('截图写入不完整')
        used += len(image)
        meta['receipts'].append(picture)
        answers = scope.batch(*QUERIES)
        settings = receipt('settings')
        if (scope.last['session'] != session or scope.last['id'] <= request
                or len(answers) != len(QUERIES) or any(not 1 <= len(v) <= 64 for v in answers)):
            raise InstrumentError('设置回读缺失或会话已变化')
        values = [value.strip(b' \r\n\0').decode('ascii') for value in answers]
        if any(not value or not value.isprintable() for value in values):
            raise InstrumentError('无效的设置回读')
        meta['settings'] = dict(zip(QUERIES, values))
        meta['receipts'].append(settings)
        meta['complete'] = True
    except (Exception, KeyboardInterrupt) as exc:
        meta['context_error'] = type(exc).__name__
        raise
    finally:
        data = (json.dumps(meta, indent=2, allow_nan=False) + '\n').encode('utf8')
        if used + len(data) > MAX_BYTES:
            raise ValueError('超过本次容量限制')
        with (dest / 'event.part').open('xb') as fp:
            if fp.write(data) != len(data):
                raise OSError('事件信息写入不完整')
        (dest / 'event.part').rename(dest / 'event.json')
    return dest


def main(argv=None):
    parser = argparse.ArgumentParser(description='仅在前台读取短波形，首次命中即留档。读取时仪器可能短暂停采。')
    parser.add_argument('--host', required=True, help='开发板名称或局域网地址')
    parser.add_argument('--output', required=True, type=Path, help='已有本地目录的绝对路径')
    parser.add_argument('--attempts', required=True, type=int, help='最大读取次数，1 至 100')
    parser.add_argument('--channel', required=True, type=int, choices=(1, 2))
    rule = parser.add_mutually_exclusive_group(required=True)
    rule.add_argument('--outside-v', nargs=2, type=float, metavar=('LOW', 'HIGH'), help='电压超出闭区间')
    rule.add_argument('--rail-run', type=int, help='同一 ADC 端点连续出现的点数，2 至 4000')
    args = parser.parse_args(argv)
    try:
        dest = run(Scope(host=args.host), args.output, args.attempts, args.channel,
                   outside_v=args.outside_v, rail_run=args.rail_run)
    except KeyboardInterrupt:
        print('已停止。若已有命中，请检查目标目录中的 event.json。', file=sys.stderr)
        return 130
    except (InstrumentError, ValueError, OSError, KeyError) as exc:
        print(f'已停止，未重试。{exc}。已保存的波形请在目标目录检查。', file=sys.stderr)
        return 2
    print('本轮未命中' if dest is None else f'已保存到 {dest}')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
