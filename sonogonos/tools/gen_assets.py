#!/usr/bin/env python3
"""글꼴과 아이콘을 커널이 읽는 비트맵으로 바꿉니다.

    python3 tools/gen_assets.py <Pretendard otf 폴더> <JetBrainsMono-Regular 글꼴 파일>

결과(assets/hangul.bin, glyphs.bin, icons.bin, assets_gen.c, assets_gen.h)는 저장소에
함께 들어 있으므로, 글꼴이나 아이콘을 바꾸거나 굵은 글씨로 쓸 새 한글을 추가했을 때만
다시 실행하면 됩니다. 필요한 것: Pillow, Node.js, Playwright.
"""
import json, re, struct, subprocess, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / 'assets'
pretendard, mono_path = Path(sys.argv[1]), sys.argv[2]

ASCII = [chr(c) for c in range(32, 127)]
SYMBOLS = list('·×÷−±←→↑↓✓•…°©₩“”‘’–—~○●■□▲▼')
JAMO = [chr(c) for c in range(0x3131, 0x3164)]
sources = ''.join(p.read_text('utf-8') for d in ('kernel', 'apps') for p in (ROOT / d).glob('*.[ch]'))
USED_HANGUL = sorted(set(re.findall('[가-힣]', sources)))

glyph_bits = bytearray()


def pack(values, bits):
    out, acc, n = bytearray(), 0, 0
    for v in values:
        acc, n = acc << bits | v, n + bits
        if n == 8:
            out.append(acc)
            acc = n = 0
    if n:
        out.append(acc << (8 - n))
    return bytes(out)


def coverage(font, ch, box, bits):
    """box(왼쪽, 위, 오른쪽, 아래) 영역을 0~(2^bits-1) 단계로 그립니다."""
    im = Image.new('L', (box[2] - box[0], box[3] - box[1]), 0)
    ImageDraw.Draw(im).text((-box[0], -box[1]), ch, font=font, fill=255)
    top = (1 << bits) - 1
    return [(v * top + 127) // 255 for v in im.tobytes()]


def make_font(name, font, chars, line, base, advance=None):
    """line = 줄 높이, base = 줄 위에서 기준선까지"""
    ascent = font.getmetrics()[0]
    missing = coverage(font, '\U000F0000', (0, 0, 30, 60), 4)
    rows = []
    for ch in sorted(set(chars)):
        if ch != ' ' and coverage(font, ch, (0, 0, 30, 60), 4) == missing:
            print(f'  {name}: {ch!r} 없음, 건너뜀')
            continue
        x0, y0, x1, y1 = font.getbbox(ch)
        adv = advance or round(font.getlength(ch))
        shift = round((advance - font.getlength(ch)) / 2) if advance else 0
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        if ch == ' ':
            w = h = 0
        rows.append(f'{{{ord(ch)},{w},{h},{x0 + shift},{y0 - ascent + base},{adv},{len(glyph_bits)}}}')
        if w and h:
            glyph_bits.extend(pack(coverage(font, ch, (x0, y0, x1, y1), 4), 4))
    return f'static const struct glyph {name}[] = {{\n' + ',\n'.join(rows) + '\n};\n', len(rows), line


def otf(weight, size):
    return ImageFont.truetype(str(pretendard / f'Pretendard-{weight}.otf'), size)


ui = otf('Regular', 15)
fonts = [
    make_font('font_ui', ui, ASCII + SYMBOLS + JAMO, 20, 15),
    make_font('font_bold', otf('SemiBold', 15), ASCII + SYMBOLS + USED_HANGUL, 20, 15),
    make_font('font_mono', ImageFont.truetype(mono_path, 13.33), ASCII, 18, 14, advance=8),
    make_font('font_big', otf('Medium', 34), list('0123456789.,-−e+ '), 42, 34),
]

# 완성형 한글 11,172자: 모두 같은 크기의 칸, 2비트(4단계)
ascent = ui.getmetrics()[0]
syllables = [chr(c) for c in range(0xAC00, 0xD7A4)]
boxes = [ui.getbbox(c) for c in syllables]
cell = (min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes))
cells = [pack(coverage(ui, c, cell, 2), 2) for c in syllables]
(OUT / 'hangul.bin').write_bytes(b''.join(cells))

# 배경화면 글자
title_font = otf('Bold', 76)
tb = title_font.getbbox('SonogonOS')
title_off = len(glyph_bits)
glyph_bits.extend(pack(coverage(title_font, 'SonogonOS', tb, 4), 4))
badge_font = otf('Bold', 46)                          # 그 옆의 네모 안에 들어가는 S
bb = badge_font.getbbox('S')
badge_off = len(glyph_bits)
glyph_bits.extend(pack(coverage(badge_font, 'S', bb, 4), 4))
(OUT / 'glyphs.bin').write_bytes(glyph_bits)

# 아이콘
APPS = ['files', 'notepad', 'terminal', 'calc', 'paint', 'mines', 'settings', 'logo', 'textfile', 'picfile']
CURSORS = ['cur_arrow', 'cur_text', 'cur_we', 'cur_ns', 'cur_nwse']
SYMS = ['sym_power', 'sym_restart', 'sym_mine', 'sym_flag']
jobs = [(n, s) for n in APPS for s in (16, 28, 44)] + [(n, 24) for n in CURSORS] + [(n, 20) for n in SYMS]
svg = {n: (OUT / 'icons' / f'{n}.svg').read_text() for n, _ in jobs}
done = subprocess.run(['node', str(ROOT / 'tools/raster.js')], check=True, capture_output=True, text=True,
                      input=json.dumps([{'svg': svg[n], 'size': s} for n, s in jobs]))
icon_bits, icon_rows = bytearray(), []
names = APPS + CURSORS + SYMS
for (n, s), px in zip(jobs, json.loads(done.stdout)):
    icon_rows.append(f'{{ICON_{n.upper()},{s},{len(icon_bits) // 4}}}')
    for i in range(0, len(px), 4):
        r, g, b, a = px[i:i + 4]
        icon_bits += struct.pack('<I', a << 24 | r << 16 | g << 8 | b)
(OUT / 'icons.bin').write_bytes(icon_bits)

# 윈도우용 EXE의 아이콘
from PIL import Image
sizes = [256, 64, 48, 32, 24, 16]
done = subprocess.run(['node', str(ROOT / 'tools/raster.js')], check=True, capture_output=True, text=True,
                      input=json.dumps([{'svg': svg['logo'], 'size': n} for n in sizes]))
logos = [Image.frombytes('RGBA', (n, n), bytes(px)) for n, px in zip(sizes, json.loads(done.stdout))]
logos[0].save(ROOT / 'windows/logo.ico', sizes=[(n, n) for n in sizes], append_images=logos[1:])

(OUT / 'assets_gen.h').write_text(f'''// tools/gen_assets.py가 만든 파일입니다. 직접 고치지 마세요.
#pragma once
enum {{ {', '.join('ICON_' + n.upper() for n in names)}, ICON_COUNT }};
#define HANGUL_X {cell[0]}
#define HANGUL_Y {cell[1] - ascent + 15}
#define HANGUL_W {cell[2] - cell[0]}
#define HANGUL_H {cell[3] - cell[1]}
#define HANGUL_ADV {round(ui.getlength('가'))}
#define HANGUL_BYTES {len(cells[0])}
#define TITLE_W {tb[2] - tb[0]}
#define TITLE_H {tb[3] - tb[1]}
#define TITLE_OFF {title_off}
#define BADGE_W {bb[2] - bb[0]}
#define BADGE_H {bb[3] - bb[1]}
#define BADGE_OFF {badge_off}
''')
(OUT / 'assets_gen.c').write_text(
    '// tools/gen_assets.py가 만든 파일입니다. 직접 고치지 마세요.\n#include "../kernel/gfx.h"\n\n'
    + '\n'.join(f[0] for f in fonts)
    + '\nconst struct font fonts[] = {\n'
    + ',\n'.join(f'    {{{n}, {f[1]}, {f[2]}}}' for n, f in zip(['font_ui', 'font_bold', 'font_mono', 'font_big'], fonts))
    + '\n};\n\nconst struct icon_ref icon_refs[] = {\n' + ',\n'.join(icon_rows) + ',\n{-1,0,0}\n};\n')
print(f'한글 {len(cells)}자 {len(cells) * len(cells[0]) // 1024}KB, 글리프 {len(glyph_bits) // 1024}KB, '
      f'아이콘 {len(icon_bits) // 1024}KB, 한글 칸 {cell}')
