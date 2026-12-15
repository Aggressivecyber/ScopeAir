# SPDX-License-Identifier: GPL-2.0-or-later
"""Optional local build step for a separately licensed MiSans VF and its license.
Run only on a local copy. Changes two lines of src/web.h. The normal build
uses locally installed fonts and does not need this step or its dependencies.
"""
import argparse
from pathlib import Path
import hashlib
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.pens.recordingPen import RecordingPen

HERE = Path(__file__).resolve().parents[1]
LOCAL_FACE = "@font-face{font-family:'MiSans';font-style:normal;font-weight:150 700;font-display:swap;src:local('MiSans VF'),local('MiSansVF'),local('MiSans')}"
LOCAL_NOTE = "<p id=\"fontNote\">界面字体使用 MiSans · <a href=\"https://hyperos.mi.com/font/zh/\" target=\"_blank\" rel=\"noreferrer\">小米</a></p>"
BUNDLED_FACE = "@font-face{font-family:'MiSans';font-style:normal;font-weight:150 700;font-display:swap;src:local('MiSans VF'),local('MiSansVF'),url('/misans.woff2?v=080a') format('woff2')}"
BUNDLED_NOTE = "<p id=\"fontNote\">界面字体使用小米 MiSans · <a href=\"/MiSans-License.pdf\" target=\"_blank\" rel=\"noreferrer\">许可协议</a></p>"


def array(name, data):
    lines = [','.join(map(str, data[i:i+28])) + ',' for i in range(0, len(data), 28)]
    print(name, len(data), hashlib.sha256(data).hexdigest())
    return 'static const unsigned char ' + name + '[] PROGMEM={\n' + '\n'.join(lines) + '\n};\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('font', type=Path, help='MiSansVF.ttf from the official distribution')
    parser.add_argument('license', type=Path, help='Matching original MiSans license PDF')
    args = parser.parse_args()
    page = HERE / 'src/web.h'
    original_html = page.read_text(encoding='utf8')
    if original_html.count(LOCAL_FACE) != 1 or original_html.count(LOCAL_NOTE) != 1:
        parser.error('Expected the original local-font src/web.h. Use a clean checkout.')
    html = original_html.replace(LOCAL_FACE, BUNDLED_FACE).replace(LOCAL_NOTE, BUNDLED_NOTE)
    license_data = args.license.read_bytes()
    if not license_data.startswith(b'%PDF-') or len(license_data) > 1024*1024:
        parser.error('Expected a MiSans license PDF of at most 1 MiB')
    out = HERE / 'private'
    out.mkdir(exist_ok=True)
    woff = out / 'misans.woff2'
    header = out / 'typeface.h'
    if header.exists() or woff.exists():
        parser.error('Local font assets already exist. Use a clean checkout.')
    original = TTFont(args.font)
    if 'MiSans' not in original['name'].getDebugName(1) or 'fvar' not in original:
        parser.error('Expected MiSans variable font')
    charmap = original.getBestCmap()
    wanted = set(ord(x) for x in html if ord(x)>31) | set(range(32,127))
    wanted &= charmap.keys()
    if not all(ord(x) in wanted for x in '时基运行采集信号源显示停止旋钮'):
        parser.error('Missing UI glyphs')
    options = subset.Options()
    options.name_IDs = ['*']
    options.name_languages = ['*']
    options.name_legacy = True
    options.recalc_bounds = False
    options.hinting = True
    options.retain_gids = False
    options.glyph_names = True
    font = TTFont(args.font, recalcTimestamp=False)
    engine = subset.Subsetter(options=options)
    engine.populate(unicodes=wanted)
    engine.subset(font)
    font.flavor = 'woff2'
    font.save(woff)
    new = TTFont(woff)
    newmap = new.getBestCmap()
    if not wanted.issubset(newmap) or any(
        new['name'].getDebugName(i) != original['name'].getDebugName(i)
        for i in (0, 1, 4, 6, 13, 14)
    ):
        raise ValueError('Font names, license information or glyphs changed')
    for weight in (330, 490, 600):
        old = original.getGlyphSet(location={'wght':weight})
        current = new.getGlyphSet(location={'wght':weight})
        for code in wanted:
            p, q = RecordingPen(), RecordingPen()
            old[charmap[code]].draw(p)
            current[newmap[code]].draw(q)
            if p.value != q.value:
                raise ValueError(f'Outline changed at U+{code:04X}, {weight}')
    preamble = '#pragma once\n// Private embedded UI resources. Copyright Xiaomi. See included MiSans license.\n'
    body = array('uiType', woff.read_bytes()) + array('uiLicense', license_data)
    header.write_bytes((preamble + body).encode('ascii'))
    page.write_bytes(html.encode('utf8'))
    print('MiSans', len(wanted), 'characters verified. Keep generated files private.')


if __name__ == '__main__':
    main()
