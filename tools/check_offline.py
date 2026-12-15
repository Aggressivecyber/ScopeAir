"""Run synthetic ScopeAir tests. No scope, Wi-Fi, USB, site configuration or firmware required."""
import argparse
import os
from pathlib import Path
import secrets
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from configure import config


def native(folder, compiler, run):
    cc = shutil.which(compiler)
    if not cc:
        raise ValueError('No C++ compiler found. Use --cxx to name a C++17 compiler.')
    # Keep the real include layout without reading or overwriting a board profile.
    for sub in ('tests', 'src', 'private'):
        (folder / sub).mkdir()
    for name in ('tests/net_policy.cpp', 'src/net_policy.h'):
        shutil.copyfile(ROOT / name, folder / name)
    header = config('10.20.30.1', 'dhcp', 'fixture', secrets.token_hex(16))
    (folder / 'private/site.h').write_text(header, encoding='ascii', newline='\n')
    exe = folder / ('net_policy.exe' if os.name == 'nt' else 'net_policy')
    run([cc, '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
         str(folder / 'tests/net_policy.cpp'), '-o', str(exe)], cc)
    run([str(exe)], cc)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--native', action='store_true', help='compile and run C++ LAN policy checks')
    parser.add_argument('--cxx', default='g++', help='C++17 compiler with GCC-compatible flags')
    parser.add_argument('--arm', action='store_true', help='run the optional ARM emulator checks')
    args = parser.parse_args()
    temp = ROOT / 'temp'
    if temp.resolve() != temp:
        raise ValueError('Unexpected redirected temp directory')
    temp.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=temp, prefix='offline-') as work:
        env = dict(os.environ, PYTHONDONTWRITEBYTECODE='1', PYTHONUTF8='1',
                   TEMP=work, TMP=work, TMPDIR=work)
        env.pop('PYTHONOPTIMIZE', None)

        def run(cmd, compiler=None):
            local = env.copy()
            if compiler:
                local['PATH'] = str(Path(compiler).parent) + os.pathsep + local.get('PATH', '')
            subprocess.run(cmd, cwd=ROOT, env=local, check=True)

        run([sys.executable, '-I', '-B', 'tools/catalog.py', '--check'])
        for test in ('lan_client_test', 'provision_test', 'display_test', 'preset_test', 'event_capture_test'):
            print('Running', test, flush=True)
            run([sys.executable, '-I', '-B', '-X', 'utf8', 'tests/' + test + '.py'])
        if args.native:
            native(Path(work), args.cxx, run)
        if args.arm:
            run([sys.executable, '-B', 'tools/build_scope.py', '--self-test'])
            run([sys.executable, '-B', 'tests/capture_speed.py'])
    print('All selected offline checks passed.')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        raise SystemExit(str(exc)) from None
