"""Build the ScopeAir ARM sender and a deterministic, source-owned mod component.
Offline only. No downloads, firmware packaging, install, disk or device commands.
"""
from __future__ import annotations

import argparse
import hashlib
import io
import os
from pathlib import Path
import re
import secrets
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MOD = ROOT / "mod" / "65-scopeair"
ELF = "scopeair-arm.elf"
ARCHIVE = "65-scopeair-components.tar"
SCRIPTS = {
    "mod.conf": 0o644,
    "uninstall.sh": 0o755,
    "rootfs/usr/bin/scopeair-menu": 0o755,
    "rootfs/usr/share/dsomod/menu.d/65-scopeair.menu": 0o644,
}
BINARY = "rootfs/usr/bin/scopeair"
FLAGS = [
    "-std=c11", "-mcpu=arm926ej-s", "-marm", "-mfloat-abi=soft", "-mabi=aapcs-linux",
    "-O3", "-Wall", "-Wextra", "-Werror", "-fno-strict-aliasing", "-fno-builtin",
    "-ffreestanding", "-fno-stack-protector", "-nostdlib", "-static",
    "-Wl,-e,_start,-z,noexecstack,-z,max-page-size=4096,-Ttext-segment=0x10000,--build-id=none",
]

def require(condition, message):
    if not condition:
        raise ValueError(message)

def local(path: Path) -> Path:
    require(path.resolve() == path and ROOT in path.parents, "Refusing a redirected project path")
    return path

def parse_id(header: bytes) -> bytes:
    # Never include the board's site.h in the ELF. Only this one fixed token is
    # passed on to the compiler, via a temporary header and never on its argv.
    lines = [s for s in header.splitlines()
             if re.match(rb"\s*#\s*define\s+SCOPE_ID\b", s)]
    require(len(lines) == 1, "Expected exactly one SCOPE_ID definition")
    match = re.fullmatch(rb'\s*#\s*define\s+SCOPE_ID\s+"([0-9a-f]{32})"\s*(?://.*)?', lines[0])
    require(match is not None, "SCOPE_ID must be a quoted 32-character lowercase hexadecimal token")
    return match.group(1)

def verify_elf(blob: bytes):
    require(len(blob) >= 52 and blob[:7] == b"\x7fELF\x01\x01\x01", "Expected ELF32 LE")
    kind, machine, _, entry, off = struct.unpack_from("<HHIII", blob, 16)
    size, count = struct.unpack_from("<HH", blob, 42)
    require((kind, machine, size) == (2, 40, 32) and 0 < count < 32, "Expected a Linux ARM executable")
    require(off + count * size <= len(blob), "Truncated program headers")
    executable = noexec_stack = False
    for index in range(count):
        typ, pos, addr, _, length, mem, flags, _ = struct.unpack_from("<8I", blob, off + size * index)
        require(typ not in (2, 3), "Unexpected dynamic loader or dynamic segment")
        if typ == 1:
            require(length <= mem and pos + length <= len(blob), "Invalid load segment")
            require(flags & 3 != 3, "Writable executable segment")
            executable |= bool(flags & 1 and addr <= entry < addr + length)
        if typ == 0x6474E551:
            noexec_stack = not flags & 1
    require(executable and noexec_stack, "Missing entry point or non-executable stack")
    for mode in (b"--view", b"--native", b"--source", b"--auto-watch", b"--auto-source", b"--await-safe"):
        require(mode + b"\0" in blob, "Missing sender mode")

def make_component(binary: bytes) -> bytes:
    # Only this exact list. Never include a launcher, an application image,
    # settings, an updater, upstream files or the contents of an entire tree.
    files = {BINARY: (0o755, binary)}
    for name, mode in SCRIPTS.items():
        data = local(MOD / name).read_bytes().replace(b"\r\n", b"\n")
        require(data.endswith(b"\n") and b"\r" not in data and b"\0" not in data, "Invalid module text")
        if mode == 0o755:
            require(data.startswith(b"#!/bin/sh\n"), "Expected shell script")
        files[name] = (mode, data)
    archive = io.BytesIO()
    with tarfile.open(fileobj=archive, mode="w", format=tarfile.USTAR_FORMAT) as tf:
        for name, (mode, data) in sorted(files.items()):
            member = tarfile.TarInfo("65-scopeair/" + name)
            member.size = len(data)
            member.mode = mode
            member.uid = member.gid = member.mtime = 0
            tf.addfile(member, io.BytesIO(data))
    payload = archive.getvalue()
    with tarfile.open(fileobj=io.BytesIO(payload)) as tf:
        require(tf.getnames() == ["65-scopeair/" + key for key in sorted(files)], "Unexpected archive contents")
        for member in tf:
            mode, data = files[member.name.split("/", 1)[1]]
            require(member.isfile() and member.mode == mode and member.uid == member.gid == 0,
                    "Invalid archive metadata")
            require(tf.extractfile(member).read() == data, "Archive verification failed")
    return payload

def build(directory: Path, token: bytes, cc: str) -> dict[str, bytes]:
    directory.mkdir()
    header = directory / "scopeair_pair.h"
    header.write_bytes(b'#define SCOPE_ID "' + token + b'"\n')
    require(not (ROOT / "scope/scopeair_pair.h").exists(), "Unexpected shadow pairing header")
    env = os.environ.copy()
    for key in ("TEMP", "TMP", "TMPDIR"):
        env[key] = str(directory)
    env["SOURCE_DATE_EPOCH"] = "0"
    for key in ("CPATH", "C_INCLUDE_PATH", "DEPENDENCIES_OUTPUT", "SUNPRO_DEPENDENCIES"):
        env.pop(key, None)
    subprocess.run([cc, *FLAGS, "-I", str(directory), "-o", str(directory / ELF), "scope/sender.c"],
                   cwd=ROOT, env=env, check=True)
    binary = (directory / ELF).read_bytes()
    verify_elf(binary)
    return {ELF: binary, ARCHIVE: make_component(binary)}

def simulate(work: Path, cc: str):
    # Self-test is entirely independent of private/site.h and its credentials.
    marker = secrets.token_hex(16).encode("ascii")
    prefix = b'#define SCOPE_ID "'
    fixture = prefix + marker + b'"\n'
    canary = secrets.token_hex(24).encode("ascii")
    token = parse_id(fixture + b'#define UNRELATED "' + canary + b'"\n')
    require(token == marker, "Wrong pairing token")
    for bad in (b"", fixture * 2, prefix + marker[:31] + b'"', prefix + b"Z" * 32 + b'"', fixture.strip() + b" extra"):
        try:
            parse_id(bad)
        except ValueError:
            continue
        raise ValueError("Accepted an invalid pairing configuration")
    one = build(work / "first", token, cc)
    two = build(work / "second", token, cc)
    require(one == two, "Two builds with identical inputs differed")
    require(all(canary not in blob for blob in one.values()), "Unrelated profile data leaked")
    print("PASS: pairing parser, ELF checks, five-member tar and byte-for-byte rebuild", flush=True)
    env = os.environ.copy()
    env["SCOPEAIR_SIM_ID"] = token.decode("ascii")
    env["PYTHONDONTWRITEBYTECODE"] = "1"
    for key in ("TEMP", "TMP", "TMPDIR"):
        env[key] = str(work)
    subprocess.run([sys.executable, "-B", "tests/scope_arm.py", str(work / "first" / ELF)],
                   cwd=ROOT, env=env, check=True)

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--self-test", action="store_true",
                    help="Build twice with an ephemeral ID and run the ELF on a mocked ARM CPU")
    ap.add_argument("--cc", default="arm-none-eabi-gcc", help="GNU Arm Embedded C compiler")
    opts = ap.parse_args()
    cc = shutil.which(opts.cc)
    require(cc is not None, "Missing arm-none-eabi-gcc on PATH, use --cc to select it")
    if not opts.self_test:
        profile = local(ROOT / "private/site.h")
        require(profile.is_file(), "Create private/site.h locally or use --self-test for a configuration-free run")
        token = parse_id(profile.read_bytes())
    tmp = local(ROOT / "temp")
    tmp.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="scope-arm-", dir=tmp) as td:
        work = local(Path(td))
        if opts.self_test:
            simulate(work, cc)
            return
        files = build(work / "actual", token, cc)
        sums = "".join(f"{hashlib.sha256(data).hexdigest()}  {name}\n" for name, data in files.items())
        files["SHA256SUMS"] = sums.encode("ascii")
        out = local(ROOT / "out/arm")
        out.mkdir(parents=True, exist_ok=True)
        for name, data in files.items():
            new = work / name
            new.write_bytes(data)
            new.replace(local(out / name))
            require((out / name).read_bytes() == data, "Output verification failed")
        print("Local ARM components in out/arm. No firmware or installer was built.")
        print(sums, end="")

if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        raise SystemExit(str(exc)) from None
