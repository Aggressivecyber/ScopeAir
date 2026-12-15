"""Compare both panel fast paths with the original sender in an emulated ARM926.
Optional --frame inputs are local 800x480 ScopeAir .wire files. No device I/O.
"""
import argparse
import os
from pathlib import Path
import random
import secrets
import struct
import subprocess
import sys

from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_BLOCK, UC_PROT_READ
from unicorn.arm_const import (UC_ARM_REG_SP, UC_ARM_REG_R0, UC_ARM_REG_LR,
                               UC_ARM_REG_PC, UC_CPU_ARM_926)

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'pc'))
from screen import rgb565

W, H = 800, 480
PIXELS = W * H
SIZE = 2 * PIXELS
STACK, STOP, FB = 0x420000, 0x410000, 0x800000


def build(ldm):
    dest = ROOT / 'temp' / 'speed'
    dest.mkdir(parents=True, exist_ok=True)
    target = dest / f'fast{ldm}.elf'
    # The benchmark never uses a deployment profile. The public sender needs
    # a temporary pairing header to compile even when no panel is attached.
    if (ROOT / 'scope' / 'scopeair_pair.h').exists():
        raise ValueError('Unexpected shadow pairing header')
    (dest / 'scopeair_pair.h').write_text(
        f'#define SCOPE_ID "{secrets.token_hex(16)}"\n', encoding='ascii', newline='\n')
    opts = ('-std=c11 -mcpu=arm926ej-s -marm -mfloat-abi=soft -mabi=aapcs-linux -O3 '
            '-Wall -Wextra -Werror -fno-strict-aliasing -fno-builtin -ffreestanding '
            '-fno-stack-protector -nostdlib -static '
            '-Wl,-e,_start,-z,noexecstack,-z,max-page-size=4096,-Ttext-segment=0x10000')
    subprocess.run(['arm-none-eabi-gcc', *opts.split(), f'-DSA_FB_LDM={ldm}',
                    '-I', str(dest), '-o', str(target), 'tests/capture_speed.c'], cwd=ROOT, check=True,
                   env=dict(os.environ, TMP=str(dest), TEMP=str(dest), TMPDIR=str(dest)))
    return target


def geometry(swap, padded=False):
    stride, x, y = (1664, 16, 1) if padded else (1600, 0, 0)
    r = 11 if swap else 0
    v = [W, H, stride // 2, H+y, x, y, 16, 0, r, 5, 0, 5, 6, 0, 11-r, 5, 0] + [0]*47
    f = [0]*32
    f[5], f[8], f[11] = stride * (H+y), 2, stride
    return v, f


def swap_rb(pixels):
    # Independent reference in little-endian byte order.
    lo, hi = pixels[::2], pixels[1::2]
    out = bytearray(SIZE)
    out[::2] = bytes((a & 224) | (b >> 3) for a, b in zip(lo, hi))
    out[1::2] = bytes(((a & 31) << 3) | (b & 7) for a, b in zip(lo, hi))
    return bytes(out)


class Arm:
    def __init__(self, path):
        self.cpu = u = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        u.ctl_set_cpu_model(UC_CPU_ARM_926)
        with path.open('rb') as stream:
            elf = ELFFile(stream)
            self.sym = {s.name: s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
            for segment in elf.iter_segments():
                if segment['p_type'] == 'PT_LOAD':
                    addr, size = segment['p_vaddr'], segment['p_memsz']
                    u.mem_map(addr & ~4095, (size + (addr & 4095) + 4095) & ~4095)
                    u.mem_write(addr, segment.data())
        u.mem_map(STACK - 0x20000, 0x20000)
        assert self.sym['image'] % 32 == 0

    def call(self, fn, arg=0, profile=False):
        u = self.cpu
        count = 0

        def block(cpu, address, size, user):
            # A32 only. Count 4-byte instruction slots, including predicated slots.
            nonlocal count
            count += size // 4

        if profile:
            hook = u.hook_add(UC_HOOK_BLOCK, block)
            u.ctl_flush_tb()
        u.reg_write(UC_ARM_REG_R0, arg)
        u.reg_write(UC_ARM_REG_LR, STOP)
        u.reg_write(UC_ARM_REG_SP, STACK)
        try:
            u.emu_start(self.sym[fn], STOP, timeout=15_000_000)
            assert u.reg_read(UC_ARM_REG_PC) == STOP and u.reg_read(UC_ARM_REG_SP) == STACK, fn
            return u.reg_read(UC_ARM_REG_R0), count
        finally:
            if profile:
                u.hook_del(hook)
                u.ctl_flush_tb()

    def set_geometry(self, v, f):
        self.cpu.mem_write(self.sym['varinfo'], struct.pack('<64I', *v))
        self.cpu.mem_write(self.sym['fixinfo'], struct.pack('<32I', *f))

    def reject_bad_layouts(self):
        # FB remains unmapped. An accidental display read here also fails the test.
        before = bytes(self.cpu.mem_read(self.sym['image'], SIZE))
        cases = [
            ({0:799}, {}), ({1:481}, {}), ({2:799}, {}), ({3:479}, {}),
            ({4:16}, {}), ({5:1}, {}), ({6:24}, {}), ({6:32}, {}), ({7:1}, {}),
            ({8:10}, {}), ({9:4}, {}), ({10:1}, {}), ({11:3}, {}), ({12:5}, {}),
            ({13:1}, {}), ({14:11}, {}), ({15:6}, {}), ({16:1}, {}), ({18:1}, {}),
            ({20:1}, {}), ({}, {5:SIZE-1}), ({}, {6:1}), ({}, {8:1}), ({}, {11:1596}),
            ({}, {5:1604*H, 11:1604}), ({2:816, 4:1}, {5:1632*H, 11:1632}),
        ]
        for v_edits, f_edits in cases:
            v, f = geometry(True)
            for data, edits in ((v, v_edits), (f, f_edits)):
                for key, value in edits.items():
                    data[key] = value
            self.set_geometry(v, f)
            assert self.call('fast_load', FB)[0] == 0
        self.set_geometry(*geometry(True))
        for addr in (0, FB+2, FB+4, FB+16):
            assert self.call('fast_load', addr)[0] == 0
        assert self.call('misaligned_load', FB)[0] == 0
        assert before == self.cpu.mem_read(self.sym['image'], SIZE)
        return len(cases) + 5

    def capture(self, data, swap, padded, old, profile):
        v, f = geometry(swap, padded)
        self.set_geometry(v, f)
        mem = bytearray([0xD3])*f[5]
        for y in range(H):
            pos = (y + v[5])*f[11] + 2*v[4]
            mem[pos:pos+2*W] = data[2*W*y:2*W*(y+1)]
        u = self.cpu
        size = (len(mem)+4095) & ~4095
        u.mem_map(FB, size, UC_PROT_READ)
        # Place the final byte next to an unmapped page when stride is tight.
        addr = FB + size - len(mem)
        u.mem_write(addr, bytes(mem))
        u.mem_write(self.sym['image'], bytes([0xCC])*SIZE)
        u.mem_write(self.sym['frame'], bytes([0xA0 if old else 0xC7])*(SIZE+512))
        kind = 'old' if old else 'fast'
        try:
            mode, reads = self.call(kind + '_load', addr, profile)
        finally:
            u.mem_unmap(FB, size)
        if not old:
            assert mode == 1 + int(swap)
            assert u.mem_read(self.sym['image'], SIZE) == data
        _, encode = self.call(kind + '_encode', mode, profile)
        self.call('finish_packet')
        header = self.sym['frame']
        length = struct.unpack('<I', u.mem_read(header+20, 4))[0]
        assert 0 < length <= SIZE
        return bytes(u.mem_read(header, length+512)), reads, encode


def compare(arms, label, data, swap=True, padded=False, profile=False):
    assert len(data) == SIZE
    expected = swap_rb(data) if swap else data
    ref, load, enc = arms[0].capture(data, swap, padded, True, profile)
    assert rgb565(ref) == expected
    results = [(load, enc)]
    for arm in arms:
        packet, load, enc = arm.capture(data, swap, padded, False, profile)
        assert packet == ref, label
        assert rgb565(packet) == expected, label
        results.append((load, enc))
    if profile:
        print(label, 'bytes', len(ref)-512, 'old / scalar / LDM (load, encode)', results, flush=True)
    return struct.unpack_from('<H', ref, 10)[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--frame', type=Path, action='append', default=[])
    args = parser.parse_args()
    if not __debug__:
        raise RuntimeError('Use Python without -O so assertions are active')
    arms = [Arm(build(ldm)) for ldm in (0, 1)]
    print('Rejected geometries per build:', [a.reject_bad_layouts() for a in arms], flush=True)
    for i, frame in enumerate(args.frame):
        pixels = rgb565(frame.read_bytes())
        assert compare(arms, f'frame-{i+1}', swap_rb(pixels), profile=True) == 6
        assert compare(arms, f'native-{i+1}', pixels, swap=False, profile=True) == 6
    rng = random.Random(0x926)
    assert compare(arms, 'constant', b'\x1f\x00'*PIXELS) == 6
    noise = rng.randbytes(SIZE)
    assert compare(arms, 'noise', noise, profile=True) == 1
    colours = struct.pack('<65536H', *range(65536))
    for swap in (False, True):
        assert compare(arms, 'all colours', (colours*6)[:SIZE], swap=swap, padded=True) == 1
    for run in (1, 2, 3, 4, 7, 8, 9, 63, 64, 65, 66, 127, 128, 799, 800, 801, 65534, 65535, 65536):
        band = b'\xe0\x07'*run + b'\x00\xf8'*run + b'\x9b\x15'
        pixels = (band*(1+SIZE//len(band)))[:SIZE]
        compare(arms, f'band-{run}', pixels, padded=bool(run & 1))
    # Exact row-reference lengths, including overlap across many rows and
    # the maximum token size. The constant tail forces the first mismatch.
    row = colours[:2*W]
    for n in (2, 3, 4, 7, 8, 9, 11, 12, 13, 127, 128, 65534, 65535, 65536):
        prefix = (row * (2+n//W))[:2*(W+n)]
        pixels = prefix + b'\xff\xff' * (PIXELS-W-n)
        assert compare(arms, f'previous-{n}', pixels, swap=bool(n & 1), padded=True) == 6
    for tail in (1, 2, 3, 7, 8, 9):
        pixels = row*(H-1) + row[:-tail*2] + b'\x00\xf8'*tail
        assert compare(arms, f'tail-{tail}', pixels) == 6
    for chance in (0.01, 0.10, 0.50, 0.90, 0.99):
        pixels = bytearray(noise)
        for x in range(2*W, SIZE, 2):
            if rng.random() < chance:
                prev = x - (2*W if rng.random() < .8 else 2)
                pixels[x:x+2] = pixels[prev:prev+2]
        compare(arms, f'random-{chance}', bytes(pixels))
    print('PASS: byte-identical packets, CRC and RGB565, both panel colours, stride and geometry guards')


if __name__ == '__main__':
    main()
