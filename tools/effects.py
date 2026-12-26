"""효과음 글자. 글꼴 없이 tools/brush.py의 붓으로 쓴다.
원래 그림처럼 왼쪽 위에서 오른쪽 아래로 작아지며 내려가고, 색과 테두리도 원래 그림의 것을 쓴다.
원래 글자가 있던 자리(area: 왼쪽, 위, 오른쪽, 아래)를 채우는 가장 큰 크기로 쓴다. 표의 말을 바꾸면 다시 찾는다.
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


def directions(steps, size):
    """다음 글자가 놓일 쪽의 가짓수. 세로로 긴 네모에서는 곧장 내려가기도 한다. 긴 말은 넷째 글자부터 같은 쪽으로 간다"""
    return product((35, 55, 75, 90) if size[1] > 1.2 * size[0] else (15, 35, 55, 75), repeat=min(3, max(1, steps)))


def rows(count):
    """두 줄로 쓸 때 다음 글자가 놓일 쪽의 가짓수. 줄 안에서는 오른쪽으로, 줄이 바뀌는 곳에서는 왼쪽 아래로 간다"""
    first = (count + 1) // 2
    return dict.fromkeys((a,) * (first - 1) + (b,) + (c,) * (count - first - 1) for a, b, c in product((0, 12, 25), (110, 125, 140, 155), (0, 12, 25)))


def flow(size, text, shrink=.88, pen=.18, slant=.2, rise=.12, wide=(.95, .82, 1.1, .7, 1.25), turns=None, limit=30.0, room=1, fold=False):
    """왼쪽 위에서 오른쪽 아래로 작아지며 내려가는 글. 가장자리에서 한 점을 띄우고 네모에 들어가는 가장 큰 크기로. 글자마다의 점들을 돌려준다.
    turns: 다음 글자가 놓이는 쪽(오른쪽이 0도, 아래가 90도). 정하지 않으면 가장 크게 쓸 수 있는 쪽을 찾는다. wide: 글자의 높이에 대한 폭. 앞의 것으로 네모를 채우지 못할 때만 다음 것을 본다. room: 글자 사이에 띄울 점.
    fold: 세 글자부터는 두 줄로 쓴다. 원래 글자가 네모를 가득 채운 그림에서, 비스듬히 내려가면 두 귀퉁이가 비어 원래보다 작아 보인다"""
    count = len(text.rstrip(brush.MARKS)); ways = [turns] if turns else list(rows(count) if fold and count > 2 else directions(count - 1, size))
    def fitted_at(tall, wide):
        for way in ways:
            letters = strung(text, tall, way, shrink, pen, slant, rise, wide, room); every = set().union(*letters)
            x0, y0, x1, y1 = (f(p[k] for p in every) for f in (min, max) for k in (0, 1)); w, h = x1 - x0 + 1, y1 - y0 + 1
            if w <= size[0] - 2 and h <= size[1] - 2:
                a, b = (size[0] - w) // 2 - x0, (size[1] - h) // 2 - y0; return [{(x + a, y + b) for x, y in dots} for dots in letters], (w + 2) * (h + 2) / (size[0] * size[1])
    def largest(wide):
        tall, step = limit, 4.0
        while tall > 5:
            found = fitted_at(tall, wide)
            if found and step == .5:
                return tall * tall * wide * (1 - .6 * abs(math.log(wide / .95))), *found                     # 크게 쓰되 보통 글자(.95)에 가깝게
            tall, step = (tall + step - step / 2, step / 2) if found else (tall - step, step)
    best = (0, None, 0)
    for w in wide:
        best = max(best, largest(w) or best, key=lambda found: found[0])
        if best[2] >= .85:
            break
    if not best[1]:
        raise ValueError(f'「{text}」이 {size}에 들어가지 않는다')
    return best[1]


def written(size, text, area, **more):
    """글의 모양. 테두리가 들어갈 한 점을 사방에 남긴다"""
    from PIL import Image
    a, b, c, d = area; out = Image.new('L', size)
    for x, y in set().union(*flow((c - a, d - b), text, **more)):
        out.putpixel((x + a, y + b), 255)
    return out


# ---- 색
def plain(size, text, area, ink=INK, line=(254, 254, 254), thick=False, **more):
    """한 색으로 쓰고 테두리를 한 점(thick이면 두 점)"""
    a, b, c, d = area; k = int(thick); return bordered(written(size, text, (a + k, b + k, c - k, d - k), **more), ink, line, thick)


def round_edge(size, text, area, ink, middle, dark, line, **more):
    """오른쪽 아래로 갈수록 어두워지는 도톰한 글자"""
    from PIL import ImageChops
    mask = written(size, text, area, **more); right, below = moved(mask, -1, 0), moved(mask, 0, -1)
    return coloured(size, (grown(mask), line), (mask, dark), (ImageChops.darker(mask, ImageChops.lighter(right, below)), middle), (ImageChops.darker(mask, ImageChops.darker(moved(mask, -1, -1), below)), ink))


def solid(size, text, area, ink, dark, side, line=(1, 0, 1), way=(1, 1), **more):
    """옆면이 있는 글자. way: 옆면이 보이는 쪽. 멀어지며 작아지는 그림은 네모에 가득 차게 쓴 것을 줄인다"""
    from PIL import Image, ImageChops
    dx, dy = way; a, b, c, d = area; deep = 2 if c - a > 20 else 1                                          # 옆면의 두께
    a, b, c, d = a + deep * (dx < 0), b + deep * (dy < 0), c - deep * (dx > 0), d - deep * (dy > 0)
    if max(c - a, d - b) >= size[0] - 4:
        face = written(size, text, (a, b, c, d), **more)
    else:
        k = (size[0] - 2) / max(c - a, d - b); whole = written(size, text, (0, 0, round((c - a) * k), round((d - b) * k)), **more)       # 네 장의 모양이 같도록 가로세로의 비율을 지킨다
        whole = whole.crop(whole.getbbox()); part = min((c - a - 2) / whole.width, (d - b - 2) / whole.height)
        small = whole.resize((max(1, round(whole.width * part)), max(1, round(whole.height * part))), Image.BOX).point(lambda v: 255 if v >= 150 else 0)
        face = Image.new('L', size); face.paste(small, ((a + c - small.width) // 2, (b + d - small.height) // 2))
    near = ImageChops.lighter(moved(face, dx, dy), ImageChops.lighter(moved(face, dx, 0), moved(face, 0, dy))); far = moved(near, dx, dy) if deep > 1 else near
    return coloured(size, (grown(ImageChops.lighter(face, ImageChops.lighter(near, far))), line), (far, side), (near, dark), (face, ink))


CREAM, BLACK, EDGE, SHADE = (255, 251, 240), (1, 0, 1), (64, 63, 64), (10, 10, 10)
RED = dict(line=(234, 0, 0), fold=True); HOLLOW = dict(ink=(254, 254, 254), line=INK)
LOOK = {                               # 그림마다 다른 색과 모양
    'dogushaa': RED, 'dogushaa-dark': dict(line=(206, 13, 10), fold=True), 'gobbaon': RED, 'dojaan': dict(fold=True), 'bagyao': dict(fold=True),
    'biri-yellow': dict(line=(255, 252, 0)), 'biri-blue': dict(line=(203, 241, 252)), 'biri-pink': dict(line=(210, 134, 203)), 'biri-green': dict(line=(83, 159, 52)),
    'rariho': dict(turns=(45, 50), shrink=.92), 'butsuri': HOLLOW, 'jakiin': HOLLOW, 'bunyaa': HOLLOW, 'bashaa': dict(**HOLLOW, fold=True),
    'dozu-1': dict(ink=BLACK, line=CREAM), 'dozu-2': dict(ink=BLACK, line=CREAM), 'gabaa': dict(ink=BLACK, line=CREAM), 'pun': dict(ink=BLACK, line=CREAM),
    'goon-1': dict(ink=BLACK, line=WHITE), 'goon-2': dict(ink=WHITE, line=BLACK), 'gan-1': dict(ink=BLACK, line=WHITE), 'gan-2': dict(ink=WHITE, line=BLACK), 'gaon-2': dict(ink=WHITE, line=BLACK),
    'boyoon': dict(ink=WHITE, line=EDGE), 'dojuu': dict(ink=(255, 0, 0), line=EDGE), 'bakaa': dict(ink=WHITE, line=INK), 'dohyuu': dict(ink=(95, 159, 191), line=EDGE), 'doggon': dict(ink=(237, 229, 0), line=EDGE)}


# 점으로 정한 작은 글자. 스무 점이 안 되는 자리에서는 붓으로 쓰면 뭉개진다
DOTS = {'쌕': '..#...#..#..# ..#...#..#..# ..#...#..#### .#.#.#.#.#..# .#.#.#.#.#..# #...#..#.#..# ............. .###########. ...........#. ...........#. ..........#..',
        '쿨': '.###########. ..........##. ...########.. ..........##. .........##.. ............. ############# ......##..... ............. .##########.. ..........#.. .##########.. .#........... .###########.',
        '으': '...####... .########. .##....##. ##......## .##....##. .########. ...####... .......... .......... ########## ##########', '르': '.########. .########. .......##. .########. .########. .##....... .########. .########. .......... ########## ##########',
        '…': '##..##..## ##..##..##',
        '달': '####.#.. #....#.. #....##. #....#.. ####.#.. ........ .######. ......#. .######. .#...... .######.', '꽉': '...####.####.##. ..####.####.##.. ....##...##.##.. ....##...##.##.. ...##...##..###. ...##...##..###. ......##....##.. .....##....##... .#########.##... .#########.##... ...........##... ................ ..###########... .###########.... .........##..... .........##..... ........##...... ........##...... .......##.......',
        '!': '..### .###. .###. .###. .###. .##.. .##.. ##... ##... ..... ..... ###.. ###..', '칵': '####.#.. ...#.#.. .###.##. ...#.#.. ..#..#.. ........ .######. ......#. ......#. ......#. .....#..'}


def tiny(size, text, x, y, gap, down=0):
    """DOTS의 글자를 나란히. down: 다음 글자가 내려오는 점"""
    wide = [DOTS[ch].index(' ') for ch in text]
    return pixels(size, [(ch, x + sum(wide[:i]) + gap * i + wide[i] / 2, y + down * i) for i, ch in enumerate(text)], letters=DOTS)


def little(size, text, area):
    """잠든 숨소리와 붙잡는 소리"""
    if not all(ch in DOTS for ch in text):
        return plain(size, text, area, CREAM, BLACK, turns=(20,))
    a, b, c, d = area; wide = [DOTS[ch].index(' ') for ch in text]; tall = max(DOTS[ch].count(' ') + 1 for ch in text); steps = max(1, len(text) - 1)
    gap = min(5, max(1, (c - a - 2 - sum(wide)) // steps)); x = (a + c - sum(wide) - gap * steps) // 2
    return bordered(tiny(size, text, max(1, x), b + 1, gap, min(2, max(0, (d - b - 1 - tall) // steps))), CREAM, BLACK)


def two_lines(size, text, area, ink, line):
    """크기가 같은 두 줄. 아래 줄이 길다"""
    from PIL import ImageChops
    a, b, c, d = area; half = (d - b) // 2; masks = [written(size, t, (a, b + half * i, c, b + half * (i + 1)), turns=(8,), shrink=.97, pen=.15, rise=.05, slant=.15) for i, t in enumerate(text.split('/'))]
    return bordered(ImageChops.lighter(*masks), ink, line)


def click(size, text, area, ink, paper):
    """작은 말풍선. 오른쪽 아래에 꼬리가 있다"""
    from PIL import Image, ImageDraw
    a, b, c, d = area; out = Image.new('L', size); pen = ImageDraw.Draw(out); low = d - 5
    pen.rounded_rectangle((a + 1, b + 1, c - 2, low), 5, fill=255); pen.polygon([(c - 8, low), (c - 4, low), (c - 4, d - 2)], fill=255)
    if all(ch in DOTS for ch in text):
        mask = tiny(size, text, a + 3, b + 2, 0)
    else:
        mask = written(size, text, (a + 1, b + 1, c - 1, low + 1), turns=(0,), rise=0, slant=0)
    return coloured(size, (grown(out), ink), (out, paper), (mask, ink))


def growl(size, text):
    """으르렁거리는 말풍선"""
    from PIL import Image, ImageDraw
    ink, paper = (35, 35, 35), (253, 253, 253); out = Image.new('L', size); d = ImageDraw.Draw(out); w, h = size
    d.ellipse((1, 1, w - 2, h - 8), fill=255); d.polygon([(13, h - 10), (21, h - 10), (17, h - 2)], fill=255)
    at = ((9, 7), (20, 9), (31, 11), (27, 25))
    mask = pixels(size, [(ch, *p) for ch, p in zip(text, at)], letters=DOTS) if len(text) <= len(at) and all(ch in DOTS for ch in text) else written(size, text, (4, 5, w - 4, h - 10), turns=(15,), pen=.15)
    return coloured(size, (grown(out), ink), (out, paper), (mask, ink))


def heavy(size, text, area, places, pen, ink, line=None, thick=1, slant=.12, rise=.1, dense=.78):
    """자리를 하나씩 정한 큰 글자. places: 글자마다 가운데 x, y, 폭, 높이. thick: 테두리의 두께. 전체가 area를 채우도록 옮기고 늘인다"""
    for _ in range(6):
        c = Canvas(size)
        for ch, (x, y, w, h) in zip(text, places):
            if ch in BLOCKS:
                c.shapes([(x + w * (a - .5) + slant * h * (.5 - b), y + h * (b - .5) - rise * w * (a - .5)) for a, b in shape] for shape in BLOCKS[ch])
            else:
                c.shapes(brush.polygons(ch, x, y, w, h, pen, slant=slant, rise=rise, dense=dense))
        mask = edge = c.mask()
        for i in range(thick if line else 0):
            edge = grown(edge, i % 2 == 1)
        a, b, p, q = edge.getbbox(); left, top, right, bottom = area
        if (a, b, p, q) == tuple(area):
            break
        k, m = (right - left) / (p - a), (bottom - top) / (q - b); pen *= math.sqrt(k * m); places = [(left + (x - a) * k, top + (y - b) * m, w * k, h * m) for x, y, w, h in places]
    return coloured(size, (edge, line or ink), (mask, ink))


def evenly(size, count):
    """말이 바뀌어 정해 둔 자리가 맞지 않을 때. 칸을 똑같이 나눈다"""
    rows = max(1, round(math.sqrt(count * size[1] / size[0]))); across = -(-count // rows); w, h = size[0] / across, size[1] / rows
    return [(w * (i % across + .5), h * (i // across + .5), w * .74, h * .8) for i in range(count)]


# 획이 아니라 덩어리로 정한 글자. 여럿이 늘어서서 화면을 누르는 소리라 묵직해야 한다. 1x1 네모 안의 점들
FOOT = [[(.36, .52), (.60, .50), (.57, .76), (.34, .78)], [(0, .74), (1, .70), (.97, .95), (.02, 1)]]
BLOCKS = {'고': [[(.10, .02), (1, 0), (.97, .30), (.88, .62), (.66, .62), (.70, .28), (.08, .31)], *FOOT],
          '도': [[(.12, .02), (.95, 0), (.91, .16), (.40, .17), (.38, .33), (.92, .31), (.86, .49), (.08, .51)], [(.36, .44), (.60, .42), (.57, .76), (.34, .78)], FOOT[1]], '―': [[(0, 0), (1, .4), (.98, .6), (.03, 1)]]}
THROWN = {'dojuu': ((255, 0, 0), (69, 0, 0), (145, 0, 0)), 'doggon': ((253, 255, 0), (121, 72, 0), (185, 125, 25)), 'baguo': (CREAM, (72, 76, 80), (128, 128, 128)), 'bishi': ((225, 225, 225), (72, 76, 80), (128, 128, 128)), 'dohyuu': ((223, 223, 191), (128, 128, 128), (128, 128, 128))}
HEAVY = {'go': dict(pen=14, ink=INK, line=WHITE, thick=3), 'do': dict(pen=14, ink=WHITE, line=INK, thick=4), 'doon': dict(pen=17, ink=WHITE), 'don': dict(pen=15, ink=WHITE, line=DARK, thick=3)}
PLACES = {'go-1': [(40, 41, 62, 58)], 'go-2': [(41, 40, 46, 62)], 'go-3': [(43, 40, 50, 46)], 'do-1': [(38, 40, 52, 66)], 'do-2': [(40, 42, 44, 50)], 'do-3': [(38, 50, 44, 46)],
          'doon': [(37, 58, 64, 94), (98, 62, 52, 70), (152, 58, 52, 84), (206, 53, 44, 20), (238, 50, 18, 74)], 'don': [(42, 41, 68, 68), (64, 108, 72, 72), (113, 62, 16, 62)]}


def draw(name, size, text, area=None):
    """area: 원래 글자가 있던 자리. 정하지 않으면 네모 전체"""
    name = name.removeprefix('fx-'); kind, *rest = name.split('-'); area = area or (0, 0, *size)
    if kind == 'throw':
        return solid(size, text, area, *THROWN[rest[0]], way=(-1, 0) if rest[0] == 'bishi' else (1, 1))
    if kind in ('zaku', 'mera'):
        return round_edge(size, text, area, *(((192, 192, 192), (123, 160, 123), (95, 126, 95)) if kind == 'zaku' else ((217, 115, 115), (169, 43, 43), (137, 25, 25))), SHADE)
    if kind in ('suu', 'guu', 'gu'):
        return little(size, text, area)
    if kind == 'bujuru':
        return two_lines(size, text, area, *((WHITE, BLACK) if rest else ((254, 254, 254), INK)))
    if kind == 'kachi':
        return click(size, text, area, *((SHADE, WHITE) if rest else (INK, (254, 254, 254))))
    if kind == 'guruu':
        return growl(size, text)
    if kind in HEAVY:
        return heavy(size, text, area, PLACES[name] if len(text) == len(PLACES[name]) else evenly(size, len(text)), **HEAVY[kind])
    if name == 'doshuu':
        return plain(size, text, area, DARK, WHITE, thick=True, room=2, limit=50)
    return plain(size, text, area, **LOOK.get(name, {}))
