"""효과음 글자. 글꼴 없이 tools/brush.py의 붓으로 쓴다.
원래 그림처럼 왼쪽 위에서 오른쪽 아래로 작아지며 내려가고, 색과 테두리도 원래 그림의 것을 쓴다. 표의 말을 바꾸면 자리와 크기는 다시 찾는다.
LOOK에 없는 id는 먹으로 쓰고 흰 테두리를 두른다."""
import math
from functools import lru_cache
from itertools import product

import brush
from lettering import DARK, INK, WHITE, Canvas, bordered, coloured, grown, moved, pixels


@lru_cache(maxsize=None)
def letter(ch, w, h, pen, slant, rise):
    """붓으로 쓴 글자 하나의 점들. 글자의 가운데가 (0, 0)이다"""
    n = int(max(w, h) * 2) + 4; mask = Canvas((n, n)).shapes(brush.polygons(ch, n / 2, n / 2, w, h, pen, slant=slant, rise=rise)).mask().tobytes()
    return frozenset((i % n - n // 2, i // n - n // 2) for i, v in enumerate(mask) if v)


def strung(text, tall, turns, shrink, pen, slant, rise, wide, room):
    """앞 글자에서 turns의 쪽으로, 닿지 않는 가장 가까운 자리에 다음 글자를. 부호는 글자의 옆에 붙인다"""
    out, near, x0, y0 = [], set(), 0, 0
    for i, ch in enumerate(text):
        n = tall * shrink ** i; _, across, down = brush.skeleton(ch)                                     # 획이 많은 글자는 조금 크게
        w, h, a = {'!': (n * .4, n * .95, 5), '~': (n * .8, n * .36, 14), '―': (n * 1.2, n * .2, 8), '…': (n * .7, n * .2, 20)}.get(ch, (n * wide * min(1.3, max(.9, across / 3)), n * min(1.25, max(.9, down / 3.2)), turns[min(i, len(turns)) - 1]))
        shape, far = letter(ch, w, h, n * pen, slant, rise), 0; a = math.radians(a)
        while True:
            x, y = round(x0 + far * math.cos(a)), round(y0 + far * math.sin(a)); dots = {(p + x, q + y) for p, q in shape}
            if not dots & near:
                break
            far += .5
        out.append(dots); x0, y0 = x, y; edge = dots
        for _ in range(room):
            edge = edge | {(p + b, q + c) for p, q in edge for b, c in ((0, 1), (1, 0), (0, -1), (-1, 0))}
        near |= edge
    return out


def directions(steps):
    """다음 글자가 놓일 쪽의 가짓수. 긴 말은 넷째 글자부터 같은 쪽으로 간다"""
    return product((15, 35, 55, 75), repeat=min(3, max(1, steps)))


def flow(size, text, shrink=.88, pen=.18, slant=.2, rise=.12, wide=.95, turns=None, limit=30.0, room=1):
    """왼쪽 위에서 오른쪽 아래로 작아지며 내려가는 글. 가장자리에서 한 점을 띄우고 네모에 들어가는 가장 큰 크기로. 글자마다의 점들을 돌려준다.
    turns: 다음 글자가 놓이는 쪽(오른쪽이 0도, 아래가 90도). 정하지 않으면 가장 크게 쓸 수 있는 쪽을 찾는다. room: 글자 사이에 띄울 점"""
    ways = [turns] if turns else list(directions(len(text.rstrip(brush.MARKS)) - 1))
    def fitted_at(tall):
        for way in ways:
            letters = strung(text, tall, way, shrink, pen, slant, rise, wide, room); every = set().union(*letters)
            x0, y0, x1, y1 = (f(p[k] for p in every) for f in (min, max) for k in (0, 1)); w, h = x1 - x0 + 1, y1 - y0 + 1
            if w <= size[0] - 2 and h <= size[1] - 2:
                a, b = (size[0] - w) // 2 - x0, (size[1] - h) // 2 - y0; return [{(x + a, y + b) for x, y in dots} for dots in letters]
    tall, step = limit, 4.0
    while tall > 5:
        found = fitted_at(tall)
        if found and step == .5:
            return found
        tall, step = (tall + step - step / 2, step / 2) if found else (tall - step, step)
    raise ValueError(f'「{text}」이 {size}에 들어가지 않는다')


def written(size, text, area=None, **more):
    """글의 모양. area: 글이 들어갈 자리(왼쪽, 위, 오른쪽, 아래). 정하지 않으면 네모 전체"""
    from PIL import Image
    a, b, c, d = area or (0, 0, *size); out = Image.new('L', size)
    for x, y in set().union(*flow((c - a, d - b), text, **more)):
        out.putpixel((x + a, y + b), 255)
    return out


# ---- 색
def plain(size, text, ink=INK, line=(254, 254, 254), up=0, thick=False, **more):
    """한 색으로 쓰고 테두리를 한 점(thick이면 두 점)"""
    return bordered(moved(written(size, text, **more), 0, -up), ink, line, thick)


def round_edge(size, text, ink, middle, dark, line, **more):
    """오른쪽 아래로 갈수록 어두워지는 도톰한 글자"""
    from PIL import ImageChops
    mask = written(size, text, **more); right, below = moved(mask, -1, 0), moved(mask, 0, -1)
    return coloured(size, (grown(mask), line), (mask, dark), (ImageChops.darker(mask, ImageChops.lighter(right, below)), middle), (ImageChops.darker(mask, ImageChops.darker(moved(mask, -1, -1), below)), ink))


def solid(size, text, ink, dark, side, line=(1, 0, 1), way=(1, 1), part=1.0, **more):
    """옆면이 있는 글자. way: 옆면이 보이는 쪽. part: 멀어지며 작아진 것. 아래 가운데를 붙잡고 줄인다"""
    from PIL import Image, ImageChops
    dx, dy = way; n = round(size[0] * part); mask = written((size[0] - 2 * abs(dx), size[1] - 2 * abs(dy)), text, **more); face = Image.new('L', size); face.paste(mask, (0 if dx >= 0 else -2 * dx, 0))
    if part < 1:
        small = face.resize((n, n), Image.BOX).point(lambda v: 255 if v >= 120 else 0); face = Image.new('L', size); low = size[1] - 1 - (2 if part > .5 else 1)
        face.paste(small, (round((size[0] - n) / 2), low - small.getbbox()[3]))                           # 옆면과 테두리가 들어갈 자리를 아래에 남긴다
    near = ImageChops.lighter(moved(face, dx, dy), ImageChops.lighter(moved(face, dx, 0), moved(face, 0, dy))); far = moved(near, dx, dy) if part > .5 else near
    return coloured(size, (grown(ImageChops.lighter(face, ImageChops.lighter(near, far))), line), (far, side), (near, dark), (face, ink))


CREAM, BLACK, EDGE, SHADE = (255, 251, 240), (1, 0, 1), (64, 63, 64), (10, 10, 10)
RED = dict(line=(234, 0, 0)); HOLLOW = dict(ink=(254, 254, 254), line=INK)
LOOK = {                               # 그림마다 다른 색과 자리
    'dogushaa': RED, 'dogushaa-dark': dict(line=(206, 13, 10)), 'gobbaon': RED,
    'biri-yellow': dict(line=(255, 252, 0)), 'biri-blue': dict(line=(203, 241, 252)), 'biri-pink': dict(line=(210, 134, 203)), 'biri-green': dict(line=(83, 159, 52)),
    'rariho': dict(turns=(45, 50), shrink=.92), 'butsuri': HOLLOW, 'jakiin': HOLLOW, 'bunyaa': HOLLOW, 'bashaa': HOLLOW,
    'dozu-1': dict(ink=BLACK, line=CREAM), 'dozu-2': dict(ink=BLACK, line=CREAM), 'gabaa': dict(ink=BLACK, line=CREAM), 'pun': dict(ink=BLACK, line=CREAM),
    'goon-1': dict(ink=BLACK, line=WHITE), 'goon-2': dict(ink=WHITE, line=BLACK), 'gan-1': dict(ink=BLACK, line=WHITE), 'gan-2': dict(ink=WHITE, line=BLACK), 'gu': dict(ink=CREAM, line=BLACK, area=(8, 6, 38, 36)),
    'boyoon': dict(ink=WHITE, line=EDGE), 'dojuu': dict(ink=(255, 0, 0), line=EDGE), 'bakaa': dict(ink=WHITE, line=INK), 'dohyuu': dict(ink=(95, 159, 191), line=EDGE), 'doggon': dict(ink=(237, 229, 0), line=EDGE)}


# 점으로 정한 작은 글자. 숨소리는 여덟 점짜리라 붓으로는 뭉개진다
DOTS = {'새': '...#...#.# ...#...#.# ...#...#.# ...#...### ..#.#..#.# ..#.#..#.# .#...#.#.# #......#.# .......#.#', '근': '.########. ........#. .......#.. .......... ########## .......... .#........ .#........ .#########',
        '쿨': '.###########. .###########. ..........##. ...########.. ..........##. .........##.. ............. ############# ......##..... ......##..... ............. .##########.. ..........#.. .##########.. .#........... .###########.',
        '으': '...####... .########. .##....##. ##......## .##....##. .########. ...####... .......... .......... ########## ##########', '르': '.########. .########. .......##. .########. .########. .##....... .########. .########. .......... ########## ##########',
        '…': '##..##..## ##..##..##',
        '딸': '###.###.#. #...#...#. #...#...## #...#...#. ###.###.#. .......... .########. ........#. .########. .#........ .########.',
        '깍': '###.###.#. ..#...#.#. ..#...#.## ..#...#.#. .#...#..#. .......... .########. ........#. ........#. ........#. .......#..'}


def breath(size, text, up):
    """잠든 숨소리. 머리 위에서 한 점씩 올라간다"""
    at = {2: ((9, 4), (24, 7)), 4: ((7, 4), (18, 4), (21, 15), (32, 15))}.get(len(text))
    if not at or not all(ch in DOTS for ch in text):
        return plain(size, text, CREAM, BLACK, up, area=(0, 3, size[0], 26), turns=(20,))
    return bordered(moved(pixels(size, [(ch, *p) for ch, p in zip(text, at)], letters=DOTS), 0, -up), CREAM, BLACK)


def two_lines(size, text, ink, line):
    """크기가 같은 두 줄. 아래 줄이 길다"""
    from PIL import ImageChops
    half = size[1] // 2; masks = [written(size, t, (0, half * i, size[0], half * (i + 1) + 1), turns=(8,), shrink=.97, pen=.15, rise=.05, slant=.15) for i, t in enumerate(text.split('/'))]
    return bordered(ImageChops.lighter(*masks), ink, line)


def click(size, text, ink, paper):
    """작은 말풍선"""
    from PIL import Image, ImageDraw
    out = Image.new('L', size); d = ImageDraw.Draw(out); wide = 11 * len(text) + 8; x = (size[0] - wide) // 2
    d.rounded_rectangle((x, 9, x + wide - 1, 28), 7, fill=255); d.polygon([(x + wide - 11, 27), (x + wide - 5, 27), (x + wide - 5, 33)], fill=255)
    mask = pixels(size, [(ch, x + 9.5 + 11 * i, 13) for i, ch in enumerate(text)], letters=DOTS) if all(ch in DOTS for ch in text) else written(size, text, (x + 2, 10, x + wide - 2, 28), turns=(0,), rise=0, slant=0)
    return coloured(size, (grown(out), ink), (out, paper), (mask, ink))


def growl(size, text):
    """으르렁거리는 말풍선"""
    from PIL import Image, ImageDraw
    ink, paper = (35, 35, 35), (253, 253, 253); out = Image.new('L', size); d = ImageDraw.Draw(out); w, h = size
    d.ellipse((1, 1, w - 2, h - 8), fill=255); d.polygon([(13, h - 10), (21, h - 10), (17, h - 2)], fill=255)
    at = ((9, 7), (20, 9), (31, 11), (27, 25))
    mask = pixels(size, [(ch, *p) for ch, p in zip(text, at)], letters=DOTS) if len(text) <= len(at) and all(ch in DOTS for ch in text) else written(size, text, (4, 5, w - 4, h - 10), turns=(15,), pen=.15)
    return coloured(size, (grown(out), ink), (out, paper), (mask, ink))


def heavy(size, text, places, pen, ink, line=None, thick=1, slant=.12, rise=.1, dense=.78):
    """자리를 하나씩 정한 큰 글자. places: 글자마다 가운데 x, y, 폭, 높이. thick: 테두리의 두께"""
    c = Canvas(size)
    for ch, (x, y, w, h) in zip(text, places):
        if ch in BLOCKS:
            c.shapes([(x + w * (a - .5) + slant * h * (.5 - b), y + h * (b - .5) - rise * w * (a - .5)) for a, b in shape] for shape in BLOCKS[ch])
        else:
            c.shapes(brush.polygons(ch, x, y, w, h, pen, slant=slant, rise=rise, dense=dense))
    mask = edge = c.mask()
    for i in range(thick if line else 0):
        edge = grown(edge, i % 2 == 1)
    return coloured(size, (edge, line or ink), (mask, ink))


def evenly(size, count):
    """말이 바뀌어 정해 둔 자리가 맞지 않을 때. 칸을 똑같이 나눈다"""
    rows = max(1, round(math.sqrt(count * size[1] / size[0]))); across = -(-count // rows); w, h = size[0] / across, size[1] / rows
    return [(w * (i % across + .5), h * (i // across + .5), w * .74, h * .8) for i in range(count)]


# 획이 아니라 덩어리로 정한 글자. 여럿이 늘어서서 화면을 누르는 소리라 묵직해야 한다. 1x1 네모 안의 점들
FOOT = [[(.36, .52), (.60, .50), (.57, .76), (.34, .78)], [(0, .74), (1, .70), (.97, .95), (.02, 1)]]
BLOCKS = {'고': [[(.10, .02), (1, 0), (.97, .30), (.88, .62), (.66, .62), (.70, .28), (.08, .31)], *FOOT],
          '도': [[(.12, .02), (.95, 0), (.91, .16), (.40, .17), (.38, .33), (.92, .31), (.86, .49), (.08, .51)], *FOOT], '―': [[(0, 0), (1, .4), (.98, .6), (.03, 1)]]}
THROWN = {'dojuu': ((255, 0, 0), (69, 0, 0), (145, 0, 0)), 'doggon': ((253, 255, 0), (121, 72, 0), (185, 125, 25)), 'baguo': (CREAM, (72, 76, 80), (128, 128, 128)), 'bishi': ((225, 225, 225), (72, 76, 80), (128, 128, 128)), 'dohyuu': ((223, 223, 191), (128, 128, 128), (128, 128, 128))}
AWAY = (1.0, .82, .6, .42)             # 멀어지는 네 장의 크기
HEAVY = {'go': dict(pen=14, ink=INK, line=WHITE, thick=3), 'do': dict(pen=14, ink=WHITE, line=INK, thick=4), 'doon': dict(pen=17, ink=WHITE), 'don': dict(pen=15, ink=WHITE, line=DARK, thick=3)}
PLACES = {'go-1': [(40, 41, 62, 58)], 'go-2': [(41, 40, 46, 62)], 'go-3': [(43, 40, 50, 46)], 'do-1': [(38, 40, 52, 66)], 'do-2': [(40, 42, 44, 50)], 'do-3': [(38, 50, 44, 46)],
          'doon': [(37, 58, 64, 94), (98, 62, 52, 70), (152, 58, 52, 84), (206, 53, 44, 20), (238, 50, 18, 74)], 'don': [(42, 41, 68, 68), (64, 108, 72, 72), (113, 62, 16, 62)]}


def draw(name, size, text):
    name = name.removeprefix('fx-'); kind, *rest = name.split('-')
    if kind == 'throw':
        return solid(size, text, *THROWN[rest[0]], way=(-1, 0) if rest[0] == 'bishi' else (1, 1), part=AWAY[int(rest[1]) - 1] if rest[1:] else 1.0)
    if kind in ('zaku', 'mera'):
        return round_edge(size, text, *(((192, 192, 192), (123, 160, 123), (95, 126, 95)) if kind == 'zaku' else ((217, 115, 115), (169, 43, 43), (137, 25, 25))), SHADE)
    if kind in ('suu', 'guu'):
        return breath(size, text, int(rest[0]) - 1)
    if kind == 'bujuru':
        return two_lines(size, text, *((WHITE, BLACK) if rest else ((254, 254, 254), INK)))
    if kind == 'kachi':
        return click(size, text, *((SHADE, WHITE) if rest else (INK, (254, 254, 254))))
    if kind == 'guruu':
        return growl(size, text)
    if kind in HEAVY:
        return heavy(size, text, PLACES[name] if len(text) == len(PLACES[name]) else evenly(size, len(text)), **HEAVY[kind])
    if name == 'doshuu':
        return plain(size, text, DARK, WHITE, thick=True, room=2, limit=50)
    return plain(size, text, **LOOK.get(name, {}))
