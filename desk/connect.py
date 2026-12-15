"""Open this board's verified LAN address in the default browser. No network changes."""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'pc'))
from scopeair import InstrumentError, Scope


def expected_page():
    # C++ raw strings use LF even on a Windows checkout. Compare the actual HTML bytes.
    source = (ROOT / 'src' / 'web.h').read_text(encoding='utf-8')
    pages = re.findall(r'=\s*(?:u8)?R"([^\s()\\]{0,16})\((.*?)\)\1"', source, re.S)
    html = [body for _, body in pages if body.lstrip().lower().startswith('<!doctype html>')]
    if len(html) != 1:
        raise InstrumentError('无法核对本地网页，请使用完整的局域网版工程。')
    return html[0].encode('utf-8')


def validate(scope):
    st = scope.status()
    if scope._get('/') != expected_page():
        raise InstrumentError('网页与本机局域网版不一致，已停止打开。')
    ctrl = scope.control()
    if not isinstance(ctrl, dict) or 'enabled' not in ctrl:
        raise InstrumentError('控制状态异常，已停止打开。')
    url = f'http://{scope.host}/'
    print(f"已确认本机 ScopeAir {st['version']}，地址为 {url}（{st['link']}）。", flush=True)
    if st.get('usb') != 1:
        print('USB 尚未就绪，请核对开发板 USB 接口、数据线和示波器前口。')
    elif st.get('kind') not in (1, 2, 6) or st.get('frameAge', 2200) >= 2200:
        print('还没有新画面。请等波形读取结束，或在示波器上选择 ScopeAir View / Control。')
    elif ctrl.get('enabled'):
        print('普通控制已开启。' if not ctrl.get('source') else '控制已开启。')
    else:
        print('仅看屏模式。')
    if ctrl.get('source'):
        print('注意，仪器面板已允许远程调节信号源，请先检查接线。')
    return url


def main(argv=None):
    parser = argparse.ArgumentParser(description='检查局域网内的 ScopeAir 并打开网页，不更改网络设置。')
    parser.add_argument('--host', help='指定开发板 IPv4 或配置中的 .local 名称')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--disconnect', action='store_true', help='只显示停止使用的方法')
    mode.add_argument('--check', '--join', action='store_true', help='只核对连接，不打开浏览器')
    args = parser.parse_args(argv)
    if args.disconnect:
        print('无需断开网络。请关闭网页或停止脚本，在示波器上选择 ScopeAir Stop 结束发送。')
        print('已开启的信号源不会自动关闭。')
        return 0
    print('正在通过局域网核对开发板…', flush=True)
    try:
        url = validate(Scope(host=args.host, timeout=4))
        if not args.check:
            os.startfile(url)
    except (RuntimeError, OSError, ValueError, KeyError, TypeError) as exc:
        print('打开失败。' + str(exc), file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
