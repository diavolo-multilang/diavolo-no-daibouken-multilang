"""그림 속의 글자와 효과음.
translations/pictures.tsv              글자가 있는 네모: 어느 그림의 어디에 있고, 언어마다 무엇이라고 쓰는지
translations/pictures/<언어>/<id>.png  투명한 바탕에 우리 글자만 있는 그림. tools/lettering.py가 그린다
translations/pictures/base/<id>.png    원래 글자를 지운 점을 같은 네모의 어느 점으로 메우는지, 말풍선에 두른 선이 어디인지. tools/erase.py가 만든다
build.py가 이것으로 로더가 읽는 diavo_lang/<언어>.pic을 만든다. 게임의 그림은 어디에도 넣지 않는다."""
import re
import struct
import zlib
from itertools import groupby
from typing import NamedTuple

from PIL import Image, PngImagePlugin

import tsv
from devenv import ROOT

TABLE, FOLDER = ROOT / 'translations' / 'pictures.tsv', ROOT / 'translations' / 'pictures'
COLUMNS = ('id', 'kind', 'sheet', 'at', 'size', 'letters', 'sum', 'base', 'ja', *tsv.LANGS, 'note')
CLEAR = (0, 0, 0)                      # 게임은 이 색을 그리지 않는다
PAINTED = 200                          # 바탕 그림에서 자리가 아니라 색을 적은 점의 불투명도
SPARE = 2                              # 효과음이 원래 글자의 자리보다 사방으로 더 클 수 있는 점


class Region(NamedTuple):
    id: str
    kind: str                          # text(글), effect(효과음), voice(말풍선의 외침과 웃음). 효과음은 플레이어가 원래 그림으로 둘 수 있고, 옮기지 않은 언어에서도 원래 그림이 나온다.
                                       # 외침은 효과음을 옮긴 언어에서는 효과음을 따라가고, 아니면 글처럼 늘 나온다
    sheet: tuple                       # 큰 그림의 크기. 게임은 그림에 이름을 붙여 두지 않으므로 크기와 내용으로 알아본다
    at: list                           # 네모의 왼쪽 위. 내용이 같은 네모가 여럿이면 모두
    size: tuple
    letters: tuple                     # 효과음에서 원래 글자가 네모의 어디에 얼마만 하게 있는지 (x, y, 폭, 높이). 글은 None
    sums: list                         # 네모의 내용. 판마다 다르면 모두
    base: str                          # 바탕: empty(모두 투명하게), map(base 그림대로 메우기), 또는 네모를 채울 색(2,2,2)
    texts: dict                        # 언어 → 글. 줄은 '/'로 나눈다
    note: str = ''


def load(path=TABLE, rows=None):
    """rows는 strings.tsv의 줄들. 표에 글이 비어 있으면 원문이 같은 줄에서 가져온다. 효과음은 비워 두면 옮기지 않은 것이다"""
    words = {r.ja: r for r in (tsv.load() if rows is None else rows)}
    head, *lines = [line.split('\t') for line in path.read_text(encoding='utf-8-sig').splitlines() if line]
    if tuple(head) != COLUMNS:
        raise ValueError(f'{path.name}: 첫 줄은 {" ".join(COLUMNS)}이어야 한다')
    out = []
    for cells in lines:
        c = dict(zip(COLUMNS, cells, strict=True)); word = words.get(c['ja']) if c['kind'] != 'effect' else None
        pair = lambda s, by: tuple(int(n) for n in s.split(by))
        out.append(Region(c['id'], c['kind'], pair(c['sheet'], 'x'), [pair(p, ',') for p in c['at'].split()], pair(c['size'], 'x'),
                          tuple(int(n) for n in re.split('[, x]', c['letters'])) if c['letters'] else None, [int(s, 16) for s in c['sum'].split()], c['base'],
                          {'ja': c['ja'], **{lang: c[lang] or (getattr(word, lang) if word else '') for lang in tsv.LANGS}}, c['note']))
    return out


def picture_sum(im):
    """네모의 내용을 나타내는 값. 로더도 똑같이 낸다"""
    return zlib.crc32(im.convert('RGB').tobytes())


def save_layer(im, text, lang, name, folder=FOLDER):
    """그림에 적힌 글을 함께 적어 둔다. 표의 글만 바뀌면 check.py가 알아챈다"""
    info = PngImagePlugin.PngInfo(); info.add_itxt('Title', text)
    (folder / lang).mkdir(parents=True, exist_ok=True)
    im.save(folder / lang / f'{name}.png', pnginfo=info, optimize=True)


def save_base(size, sources, name, folder=FOLDER):
    """{점: 가져올 자리 (x, y)나 칠할 색 (빨강, 초록, 파랑)}. 자리는 불투명한 점의 빨강과 초록이 x와 y이고, 256부터는 파랑의 아래 네 자리와 위 네 자리에 넘친다.
    색은 조금 투명한 점으로 적는다"""
    im = Image.new('RGBA', size)
    for at, what in sources.items():
        im.putpixel(at, (*what, PAINTED) if len(what) == 3 else (what[0] & 255, what[1] & 255, what[0] >> 8 | what[1] >> 8 << 4, 255))
    (folder / 'base').mkdir(parents=True, exist_ok=True)
    im.save(folder / 'base' / f'{name}.png', optimize=True)


def dots(im, alphas=range(128, 256)):
    """{(x, y): 색}. 투명하지 않은 점만"""
    data, w = im.convert('RGBA').tobytes(), im.width
    return {(i % w, i // w): tuple(data[4 * i:4 * i + 3]) for i, alpha in enumerate(data[3::4]) if alpha in alphas}


def extent(at):
    """점들이 차지하는 자리 (x, y, 폭, 높이)"""
    x, y = min(x for x, _ in at), min(y for _, y in at); return x, y, max(x for x, _ in at) - x + 1, max(y for _, y in at) - y + 1


def layer(r, lang, folder=FOLDER):
    return dots(Image.open(folder / lang / f'{r.id}.png'))


def base(r, folder=FOLDER):
    """{점: 가져올 자리 (x, y)나 칠할 색 (빨강, 초록, 파랑)}"""
    if r.base != 'map':
        return {}
    im = Image.open(folder / 'base' / f'{r.id}.png')
    return {at: (a | (c & 15) << 8, b | (c >> 4) << 8) for at, (a, b, c) in dots(im, (255,)).items()} | dots(im, (PAINTED,))


def ground(r):
    """글자가 없는 점의 색. 원래대로 두면 None"""
    return CLEAR if r.base == 'empty' else None if r.base == 'map' else tuple(int(n) for n in r.base.split(','))


def steps(r, lang, folder=FOLDER):
    """왼쪽 위부터 점마다 할 일: None(원래대로), 색, ('from', x, y)"""
    w, h = r.size
    out = [ground(r)] * (w * h)
    for (x, y), what in base(r, folder).items():
        out[y * w + x] = what if len(what) == 3 else ('from', *what)
    for (x, y), colour in layer(r, lang, folder).items():
        out[y * w + x] = colour
    return out


def encode(regions, lang, folder=FOLDER):
    """<언어>.pic. 모양은 docs/superpowers/specs의 5단계 설계 5장과 6단계 설계 6장에 있다"""
    regions = [r for r in regions if r.texts[lang]]
    out = [b'DPIC', struct.pack('<HH', 1, len(regions))]; optional = {'effect', 'voice'} if any(r.kind == 'effect' for r in regions) else set()
    for r in regions:
        colours, runs, i = [], [], 0                           # runs: [종류, 점 수, 색 번호나 가져올 자리]
        for step, same in groupby(steps(r, lang, folder)):
            n = len(list(same))
            if step and step[0] == 'from':
                for i in range(i, i + n):                      # 가져올 자리도 나란하면 한 번에 가져온다
                    last = runs[-1] if runs else [None]
                    if last[0] == 2 and last[1] < 0x3FFF and i % r.size[0] and step[1:] == (last[2][0] + last[1], last[2][1]):
                        last[1] += 1
                    else:
                        runs.append([2, 1, step[1:]])
                i += 1
            else:
                if step and step not in colours:
                    colours.append(step)
                runs += [[1 if step else 0, min(0x3FFF, n - k), colours.index(step) if step else None] for k in range(0, n, 0x3FFF)]
                i += n
        body = b''.join(struct.pack('<H', kind << 14 | n) + (b'' if kind == 0 else bytes([what]) if kind == 1 else struct.pack('<HH', *what)) for kind, n, what in runs)
        out += [struct.pack('<4H4B', *r.sheet, *r.size, len(r.at), len(r.sums), len(colours), r.kind in optional), *(struct.pack('<HH', *p) for p in r.at),
                *(struct.pack('<I', s) for s in r.sums), *(bytes((*c, 0)) for c in colours), struct.pack('<I', len(body)), body]
    return b''.join(out)


def build(path=TABLE, folder=FOLDER, rows=None):
    """배포 파일의 이름과 내용. 표와 그림이 어긋나면 만들지 않는다"""
    regions = load(path, rows); wrong = problems(regions, folder)
    if wrong:
        raise SystemExit('그림 속의 글자에 오류가 있어 만들지 않았다. python tools/check.py로 확인할 것\n' + '\n'.join(wrong[:20]))
    return {f'{lang}.pic': encode(regions, lang, folder) for lang in tsv.LANGS}


def compose(original, r, lang, folder=FOLDER):
    """원래 네모로 게임이 보여 줄 그림을 만든다. 로더가 하는 일과 같다"""
    source, shown = original.convert('RGB'), original.convert('RGB')
    for i, step in enumerate(steps(r, lang, folder) if r.texts[lang] else ()):      # 옮기지 않은 효과음은 원래 그림 그대로다
        if step:
            shown.putpixel((i % r.size[0], i // r.size[0]), source.getpixel(step[1:]) if step[0] == 'from' else step)
    return shown


def problems(regions, folder=FOLDER):
    """표와 그림이 서로 맞는지"""
    out, squares = [], []
    for r in regions:
        w, h = r.size
        if r.kind not in ('text', 'effect', 'voice'):
            out.append(f'{r.id}: kind는 text, effect, voice 중 하나다 ({r.kind})'); continue
        if not re.fullmatch(r'empty|map|\d+,\d+,\d+', r.base):
            out.append(f'{r.id}: base는 empty, map이나 색이다 ({r.base})'); continue
        if r.kind == 'effect' and not r.letters:
            out.append(f'{r.id}: letters에 원래 글자의 자리를 적는다'); continue
        for x, y in r.at:
            if x + w > r.sheet[0] or y + h > r.sheet[1]:
                out.append(f'{r.id}: {x, y}이 그림 밖으로 나간다')
            out += [f'{r.id}: {name}과 겹친다' for name, sheet, a, b, c, d, sums in squares if sheet == r.sheet and a < x + w and x < a + c and b < y + h and y < b + d
                    and ((a, b, c, d) != (x, y, w, h) or sums & set(r.sums))]                                # 크기가 같은 다른 그림의 같은 자리는 내용으로 가려진다
            squares.append((r.id, r.sheet, x, y, w, h, set(r.sums)))
        if r.base == 'map' and not (folder / 'base' / f'{r.id}.png').exists():
            out.append(f'{r.id}: 바탕 그림이 없다')
        else:
            sources = {at: what for at, what in base(r, folder).items() if len(what) == 2}
            out += [f'{r.id}: 바탕 {at}이 네모 밖에서 가져온다' for at, (x, y) in sources.items() if x >= w or y >= h]
            out += [f'{r.id}: 바탕 {at}이 지워지는 점에서 가져온다' for at, s in sources.items() if s in sources]
        for lang in tsv.LANGS:
            path = folder / lang / f'{r.id}.png'
            if not r.texts[lang]:
                if r.kind != 'effect':
                    out.append(f'{r.id}: {lang} 글이 없다')
                elif path.exists():
                    out.append(f'{r.id}: {lang} 그림이 있는데 표에는 글이 없다')
            elif not path.exists():
                out.append(f'{r.id}: {lang} 그림이 없다')
            else:
                with Image.open(path) as im:
                    size, title = im.size, im.info.get('Title', '')
                if size != r.size:
                    out.append(f'{r.id}: {lang} 그림의 크기가 {size}인데 네모는 {r.size}다')
                if title != r.texts[lang]:
                    out.append(f'{r.id}: {lang} 그림에는 「{title}」이라고 적혀 있는데 표에는 「{r.texts[lang]}」이다')
                if r.kind == 'effect':
                    (x, y, w, h), (a, b, c, d) = r.letters, extent(layer(r, lang, folder))
                    if a < x - SPARE or b < y - SPARE or a + c > x + w + SPARE or b + d > y + h + SPARE:
                        out.append(f'{r.id}: {lang} 글자가 원래 글자의 자리({x},{y} {w}x{h})를 벗어난다 ({a},{b} {c}x{d})')
    return out
