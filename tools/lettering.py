"""그림에 들어갈 글자를 그린다.
    python tools/lettering.py [id…]            표의 글로 translations/pictures/<언어>/<id>.png를 다시 그린다
    python tools/lettering.py --show <그림 폴더>  게임에서 꺼낸 그림에 얹어 build/lettering/에 보여 준다
글꼴은 모두 OFL이다. 설치되어 있어야 한다: Gmarket Sans(TTF), 나눔스퀘어 Bold, Bebas Neue. 효과음은 글꼴 없이 tools/effects.py가 그린다.
따로 배치를 정하지 않은 언어는 BOXES의 네모 안에 줄마다 가운데로, 들어가는 가장 큰 크기로 쓴다."""
import argparse
import math
import os
from pathlib import Path

import devenv

BOLD, MEDIUM, NARROW, SMALL = 'GmarketSansTTFBold.ttf', 'GmarketSansTTFMedium.ttf', 'BebasNeue-Regular.ttf', 'NanumSquareB.ttf'
Z = 8                                  # 여덟 배로 그린 뒤 줄인다
WHITE, PALE, INK, GREY_INK, DARK = (255, 255, 255), (223, 223, 223), (1, 1, 1), (9, 9, 9), (35, 35, 35)       # (0, 0, 0)은 투명해진다


def font_file(name):
    folders = [Path(os.environ['LOCALAPPDATA']) / 'Microsoft/Windows/Fonts', Path(os.environ['WINDIR']) / 'Fonts']
    for path in (f / name for f in folders):
        if path.exists():
            return str(path)
    raise SystemExit(f'글꼴 {name}이 설치되어 있지 않다. OFL 글꼴이므로 배포처에서 받아 설치한 뒤 다시 돌린다')


class Canvas:
    """네모와 크기가 같은 판. 글자의 모양만 모은다"""

    def __init__(self, size):
        from PIL import Image
        self.size, self.big = size, Image.new('L', (size[0] * Z, size[1] * Z))

    def _add(self, shape, cx, cy):
        from PIL import Image, ImageChops
        part = Image.new('L', self.big.size); part.paste(shape, (round(cx * Z - shape.width / 2), round(cy * Z - shape.height / 2)))
        self.big = ImageChops.lighter(self.big, part)

    def letter(self, ch, cx, cy, size, font=BOLD, angle=0, wide=1.0, tall=1.0, ink=True, corners=None):
        """글자 하나. ink면 보이는 부분의 가운데를, 아니면 글자 칸의 가운데를 (cx, cy)에 놓는다. corners는 네 귀퉁이를 옮길 비율"""
        from PIL import Image, ImageDraw, ImageFont
        f = ImageFont.truetype(font_file(font), round(size * Z)); x0, y0, x1, y1 = f.getbbox(ch)
        if ink:
            shape = Image.new('L', (max(1, x1 - x0), max(1, y1 - y0))); ImageDraw.Draw(shape).text((-x0, -y0), ch, fill=255, font=f)
        else:
            up, down = f.getmetrics(); shape = Image.new('L', (max(1, round(f.getlength(ch))), up + down)); ImageDraw.Draw(shape).text((0, 0), ch, fill=255, font=f)
        w, h = max(1, round(shape.width * wide)), max(1, round(shape.height * tall)); shape = shape.resize((w, h), Image.LANCZOS)
        if corners:                                            # 손으로 쓴 것처럼 비뚤게
            pad = round(max(w, h) * .2); room = Image.new('L', (w + 2 * pad, h + 2 * pad)); room.paste(shape, (pad, pad)); w, h = room.size
            (a, b), (c, d), (e, g), (i, j) = corners
            shape = room.transform((w, h), Image.QUAD, (a * w, b * h, c * w, h + d * h, w + e * w, h + g * h, w + i * w, j * h), Image.BICUBIC)
        if angle:
            shape = shape.rotate(angle, Image.BICUBIC, expand=True)
        self._add(shape, cx, cy); return self

    def line(self, text, cx, cy, size, font=BOLD, gap=0.0, wide=1.0, tall=1.0):
        """가로 한 줄. gap은 글자 사이에 더할 폭"""
        widths = [advance(ch, size, font) * wide + gap for ch in text]; x = cx - (sum(widths) - gap) / 2
        for ch, w in zip(text, widths):
            self.letter(ch, x + (w - gap) / 2, cy, size, font, wide=wide, tall=tall, ink=False); x += w
        return self

    def column(self, text, cx, top, size, step, font=BOLD):
        """세로 한 줄. 띄어쓰기는 반 칸이고, 줄표와 줄임표는 세운다"""
        y = top
        for ch in text:
            if ch == ' ':
                y += step * .4; continue
            if ch in '…―':
                self.letter(ch, cx, y + step / 2, size, font, angle=90)
            else:
                self.letter(ch, cx, y + step / 2, size, font, ink=False)
            y += step
        return self

    def tilted(self, text, cx, cy, size, turns, gap=2.0, font=BOLD, wide=1.0, tall=1.0):
        """가로 한 줄을 글자마다 기울여서. 간격은 보이는 부분끼리 잰다. 작은따옴표는 위에 붙인다"""
        from PIL import ImageFont
        f = ImageFont.truetype(font_file(font), round(size * Z)); boxes = [f.getbbox(ch) for ch in text]
        widths = [(b[2] - b[0]) / Z * wide for b in boxes]; x = cx - (sum(widths) + gap * (len(text) - 1)) / 2; high = max(b[3] - b[1] for b in boxes) / Z * tall
        for i, (ch, w, b) in enumerate(zip(text, widths, boxes)):
            up = (high - (b[3] - b[1]) / Z * tall) / 2 if ch == "'" else 0
            self.letter(ch, x + w / 2, cy - up, size, font, angle=turns[i % len(turns)], wide=wide, tall=tall); x += w + gap
        return self

    def arc(self, text, centre, radius, size, font=BOLD, gap=0.0, tall=1.0):
        """위로 볼록한 호를 따라"""
        widths = [advance(ch, size, font) + gap for ch in text]; at = -(sum(widths) - gap) / 2
        for ch, w in zip(text, widths):
            a = (at + (w - gap) / 2) / radius; at += w
            self.letter(ch, centre[0] + radius * math.sin(a), centre[1] - radius * math.cos(a), size, font, angle=-math.degrees(a), tall=tall, ink=False)
        return self

    def shapes(self, shapes):
        """점들로 정한 모양들. tools/brush.py의 획"""
        from PIL import ImageDraw
        d = ImageDraw.Draw(self.big)
        for shape in shapes:
            d.polygon([(x * Z, y * Z) for x, y in shape], fill=255)
        return self

    def mask(self, level=128):
        from PIL import Image
        return self.big.resize(self.size, Image.BOX).point(lambda v: 255 if v >= level else 0)


def advance(ch, size, font):
    from PIL import ImageFont
    return ImageFont.truetype(font_file(font), round(size * Z)).getlength(ch) / Z


def width(text, size, font, gap=0.0):
    return sum(advance(ch, size, font) + gap for ch in text) - gap


# ---- 색 입히기
def moved(mask, dx, dy):
    from PIL import Image
    out = Image.new('L', mask.size); out.paste(mask, (dx, dy)); return out


def grown(mask, square=False):
    from PIL import ImageChops
    out = mask
    for d in [(a, b) for a in (-1, 0, 1) for b in (-1, 0, 1) if square or not a or not b]:
        out = ImageChops.lighter(out, moved(mask, *d))
    return out


def coloured(size, *layers):
    """(모양, 색)을 아래에서 위로"""
    from PIL import Image
    out = Image.new('RGBA', size)
    for mask, colour in layers:
        out.paste((*colour, 255), (0, 0), mask)
    return out


def bordered(mask, fill, line, thick=False):
    edge = grown(mask); edge = grown(edge, True) if thick else edge
    return coloured(mask.size, (edge, line), (mask, fill))


def wooden(mask):
    """로고: 가장자리가 조금 어두운 주황 글자와 오른쪽 아래의 그림자"""
    from PIL import ImageChops
    shadow = ImageChops.lighter(moved(mask, 1, 1), ImageChops.lighter(moved(mask, 2, 2), moved(mask, 3, 3)))
    core = ImageChops.invert(grown(ImageChops.invert(mask)))
    return coloured(mask.size, (ImageChops.lighter(shadow, moved(mask, 0, 1)), (139, 75, 6)), (ImageChops.lighter(moved(mask, 1, 2), moved(mask, 2, 2)), (118, 61, 1)), (mask, (249, 143, 0)), (core, (255, 159, 0)))


# ---- 점으로 정한 글자. 40x40 말풍선에는 글꼴을 줄여 쓰면 획이 뭉개진다
PIXELS = {'A': '.##. #..# #..# #### #..# #..# #..#', 'B': '###. #..# #..# ###. #..# #..# ###.', 'C': '.### #... #... #... #... #... .###', 'D': '###. #..# #..# #..# #..# #..# ###.',
          'E': '### #.. #.. ##. #.. #.. ###', 'F': '### #.. #.. ##. #.. #.. #..', 'G': '.### #... #... #.## #..# #..# .###', 'H': '#..# #..# #..# #### #..# #..# #..#',
          'I': '# # # # # # #', 'L': '#.. #.. #.. #.. #.. #.. ###', 'M': '#...# ##.## #.#.# #.#.# #...# #...# #...#', 'O': '.##. #..# #..# #..# #..# #..# .##.',
          'R': '###. #..# #..# ###. #.#. #..# #..#', 'S': '.### #... #... .##. ...# ...# ###.', 'T': '### .#. .#. .#. .#. .#. .#.', 'U': '#..# #..# #..# #..# #..# #..# .##.',
          'V': '#.# #.# #.# #.# #.# .#. .#.', 'Z': '#### ...# ..#. .#.. .#.. #... ####', 'z': '... ... ### ..# .#. #.. ###', '!': '# # # # # . #', ' ': '. . . . . . .',
          '아': '.###..#. #...#.#. #...#.#. #...#.#. #...#.## #...#.#. #...#.#. .###..#. ......#.', '리': '#####..# ....#..# ....#..# #####..# #......# #......# #......# #####..# .......#',
          '베': '#..#.#.# #..#.#.# #..#.#.# ####.#.# #..###.# #..#.#.# #..#.#.# ####.#.# .....#.#', '데': '####.#.# #....#.# #....#.# #....#.# #..###.# #....#.# #....#.# ####.#.# .....#.#',
          '르': '.######. ......#. ......#. .######. .#...... .#...... .######. ........ ########', '치': '..##...# .......# ######.# ..##...# ..##...# .#..#..# #....#.# .......# .......#',
          '글': '.######. ......#. ########  ........ .######. ......#. .######. .#...... .######.', '로': '.######. ......#. .######. .#...... .######. ...##... ...##... ...##... ########',
          '의': '..###..# .#...#.# .#...#.# .#...#.# ..###..# .......# ######.# .......# .......#', '몫': '..####.. ..#..#.. ..####.. ...##... ######## ###..#.. ..#..#.. ..#.#.#. ..##...#',
          '이': '.###...# #...#..# #...#..# #...#..# #...#..# #...#..# #...#..# .###...# .......#', '다': '#####.#. #.....#. #.....#. #.....#. #.....## #.....#. #.....#. #####.#. ......#.',
          '우': '..####.. .#....#. .#....#. ..####.. ........ ######## ...##... ...##... ...##...', '바': '#...#.#. #...#.#. #...#.#. #####.#. #...#.## #...#.#. #...#.#. #####.#. ......#.',
          '샤': '..#...#. ..#...#. ..#...## ..#...#. .#.#..#. .#.#..## #...#.#. #...#.#. ......#.', '앗': '.###..#. #...#.#. #...#.## .###..#. ......#. ...#.... ...#.... ..#.#... .#...#..',
          '시': '..#....# ..#....# ..#....# ..#....# .#.#...# .#.#...# #...#..# #...#..# .......#', '싯': '..#....# ..#....# .#.#...# #...#..# ........ ...#.... ...#.... ..#.#... .#...#..',
          '휴': '...##... .######. ..####.. .#....#. ..####.. ######## ..#..#.. ..#..#.. ..#..#..'}
TINY = {'오': '..###.. .#...#. .#...#. ..###.. ...#... ...#... #######', '라': '####.#. ...#.#. ####.## #....#. ####.#. .....#.', '아': '.##..#. #..#.#. #..#.#. #..#.## #..#.#. #..#.#. .##..#.'}


def pixels(size, rows, zoom=1, gap=1, letters=PIXELS):
    """[(글, 가운데 x, 위 y)]"""
    from PIL import Image
    out = Image.new('L', size)
    for text, cx, top in rows:
        shapes = [letters[ch].split() for ch in text]; x = round(cx - (sum(len(s[0]) * zoom + gap for s in shapes) - gap) / 2)
        for s in shapes:
            for j, row in enumerate(s):
                for i, dot in enumerate(row):
                    if dot == '#':
                        out.paste(255, (x + i * zoom, top + j * zoom, x + (i + 1) * zoom, top + (j + 1) * zoom))
            x += len(s[0]) * zoom + gap
    return out


def small(size, letters, font=SMALL):
    """[(글자, 왼쪽, 위, 폭, 높이)]. 글자를 정해진 점 수에 꼭 맞춘다"""
    from PIL import Image, ImageDraw, ImageFont
    out, f = Image.new('L', size), ImageFont.truetype(font_file(font), 200)
    for ch, x, y, w, h in letters:
        if (w, h) == (7, 7) and ch in TINY:
            out.paste(255, (0, 0), moved(pixels(size, [(ch, 3.5, 0)], letters=TINY), x, y)); continue
        a, b, c, d = f.getbbox(ch); shape = Image.new('L', (c - a, d - b)); ImageDraw.Draw(shape).text((-a, -b), ch, fill=255, font=f)
        out.paste(shape.resize((w, h), Image.BOX).point(lambda v: 255 if v >= 112 else 0), (x, y))
    return out


# ---- 그림마다의 배치
BOXES = {                              # 원래 글자가 있던 자리: 왼쪽, 위, 오른쪽, 아래
    'name': (10, 6, 334, 37), 'floor-word': (4, 7, 76, 36), 'floor-unit': (4, 7, 38, 36), 'logo': (126, 88, 290, 198), 'stamp': (4, 2, 86, 14), 'scrawl': (22, 12, 244, 134),
    'panel-scream': (226, 74, 318, 212), 'panel-growth': (160, 114, 266, 304), 'panel-retreat': (76, 14, 334, 212), 'shout': (4, 8, 36, 32), 'shout-ora': (13, 3, 38, 36),
    'balloon-rest': (28, 1, 39, 12), 'balloon-giggle': (4, 8, 36, 30)}


def fitted(size, lines, box, font, gap=0.0, leading=1.15, limit=99.0):
    """줄마다 가운데로, 네모에 들어가는 가장 큰 크기로"""
    x0, y0, x1, y1 = box; n = limit
    while n > 5 and (max(width(t, n, font, gap) for t in lines) > x1 - x0 or n * leading * len(lines) > y1 - y0 + n * (leading - .75)):
        n -= .5
    out, step = Canvas(size), n * leading
    for i, t in enumerate(lines):
        out.line(t, (x0 + x1) / 2, (y0 + y1) / 2 + (i - (len(lines) - 1) / 2) * step, n, font, gap)
    return out


def name(size, text, lang):
    biggest = 29 if lang == 'ko' else 26
    n = min(biggest, biggest * 322 / width(text, biggest, MEDIUM, 1))
    return bordered(Canvas(size).line(text, 172, 21.5, n, MEDIUM, 1).mask(), (2, 2, 2), WHITE)


def floor_word(size, text, lang):
    n = 29 if lang == 'ko' else 31; right = 68
    return bordered(Canvas(size).line(text, right - width(text, n, MEDIUM, 1) / 2, 21.5, n, MEDIUM, 1).mask(), (2, 2, 2), WHITE)


def floor_unit(size, text, lang):
    n = 29 if lang == 'ko' else 31
    return bordered(Canvas(size).line(text, 6 + width(text, n, MEDIUM) / 2, 21.5, n, MEDIUM).mask(), (2, 2, 2), WHITE)


def logo(size, text, lang):
    c, lines = Canvas(size), text.split('/')
    if lang == 'ko':
        for ch, x, y, n, a in zip(lines[0], (146, 185, 222, 261), (111, 109, 110, 111), (39, 37, 39, 37), (7, -4, 3, -7)):
            c.letter(ch, x, y, n, angle=a)
        c.letter(lines[1], 204, 143, 22, angle=3)
        for ch, x, y, n, a in zip(lines[2], (166, 208, 250), (175, 176, 175), (40, 40, 41), (5, -3, 4)):
            c.letter(ch, x, y, n, angle=a)
        return wooden(c.mask())
    if lang == 'en':
        top, middle, bottom = (t.upper() for t in lines)
        c.tilted(top, 212, 111, 30, (5, -3, 4, -4, 3, 5, -4, 0, -6), 1.8, wide=.78, tall=1.08).tilted(middle, 212, 145, 20, (4, -3, 3, -4, 4), 2.5).tilted(bottom, 212, 177, 25, (4, -3, 3, -4, 3, -3, 4, -3, 4), 2.4, wide=.84, tall=1.1)
        return wooden(c.mask())
    return wooden(fitted(size, lines, BOXES['logo'], BOLD).mask())


def stamp(size, text, lang, ink):
    c = Canvas(size)
    if lang == 'ko':
        for ch, x, y, a in zip(text.replace(' ', ''), (12, 25, 39.5, 58, 73), (20.5, 13, 8.5, 8.5, 13), (26, 16, 5, -8, -17)):
            c.letter(ch, x, y, 16, angle=a)
    else:
        c.arc(text.upper(), (45, 66), 57, 13.5, NARROW, .7)
    return coloured(size, (c.mask(), ink))


def scream(size, text, lang):
    from PIL import Image, ImageChops
    lines = text.split('/')
    if lang != 'ko':
        c = Canvas(size); y = 88
        for t in ' '.join(lines).upper().split():
            n = min(30, 30 * 84 / width(t, 30, NARROW, .6)); c.line(t, 272, y, n, NARROW, .6); y += 26
        return bordered(c.mask(), INK, PALE, True)
    words, end = lines[1].rstrip('―!'), lines[1][-1]
    c = Canvas(size).column(lines[0], 292, 72, 24, 21.5, MEDIUM).column(words, 268, 82, 23, 19.5, MEDIUM).letter(end, 249, 297, 20)
    dash = Image.new('L', size); dash.paste(255, (248, 160, 251, 284))                      # 길게 끄는 줄은 원래 그림처럼 옆 줄에
    return bordered(ImageChops.lighter(c.mask(), dash), INK, PALE, True)


def growth(size, text, lang):
    c, lines = Canvas(size), text.split('/')
    if lang == 'ko':
        for t, x in zip(lines, (254, 217, 178)):
            c.column(t, x, 117, 23, 21, MEDIUM)
    else:
        c = fitted(size, [t.upper() for t in lines], BOXES['panel-growth'], NARROW, .8, 1.12, 33)
    return bordered(c.mask(), GREY_INK, WHITE)


def retreat(size, text, lang):
    c, (top, bottom) = Canvas(size), text.split('/')
    if lang == 'ko':
        c.line(top, 237, 26, 17.5, MEDIUM, -.4).line(bottom, 206, 199, 25)
    else:
        for t, x, y, room, big in ((top, 238, 26, 186, 20), (bottom, 206, 199, 250, 31)):
            n = min(big, big * room / width(t.upper(), big, NARROW, 1)); c.line(t.upper(), x, y, n, NARROW, 1)
    return bordered(c.mask(), GREY_INK, WHITE)


CROOKED = [((.05, 0), (-.04, .05), (.06, -.03), (-.05, .04)), ((-.05, .04), (.04, -.04), (-.03, .05), (.05, -.05)), ((.03, -.05), (.05, .03), (-.06, .04), (.02, .06)), ((-.03, .05), (-.05, -.03), (.04, .03), (.04, -.04))]


def scrawl(size, text, lang):
    """비뚤게 갈겨쓴 글. 가운데 말만 속이 비었다"""
    first, middle, last = text.split('/'); solid, hollow = Canvas(size), Canvas(size)
    if lang == 'ko':
        places = [(solid, first, ((218, 52), (222, 100)), 42, (-6, 8)), (hollow, middle, ((172, 38), (178, 80), (134, 58), (138, 101)), 40, (6, -7, 5, -6)),
                  (solid, last, ((84, 30), (88, 62), (54, 48), (56, 82), (26, 50), (28, 82), (46, 114)), 30, (7, -6, 5, -8, 6, -5, 9))]
        for c, t, at, n, turn in places:
            for i, (ch, (x, y)) in enumerate(zip(t, at)):
                c.letter(ch, x, y, n * (1 if i % 2 else 1.08), MEDIUM, angle=turn[i], corners=CROOKED[i % 4])
    else:
        for c, t, x, y, n in ((solid, first, 76, 34, 46), (hollow, middle, 128, 76, 50), (solid, last, 196, 116, 46)):
            t = t.upper(); n = min(n, n * 132 / width(t, n, NARROW, 2)); at = x - width(t, n, NARROW, 2) / 2
            for i, ch in enumerate(t):
                w = advance(ch, n, NARROW); c.letter(ch, at + w / 2, y + (3 if i % 2 else -2), n, NARROW, angle=(4, -5, 3, -4)[i % 4], ink=False, corners=CROOKED[i % 4]); at += w + 2
    outline = grown(hollow.mask())
    return coloured(size, (grown(solid.mask()), DARK), (solid.mask(), WHITE), (outline, WHITE), (hollow.mask(), DARK))


# 40x40 말풍선. 점으로 정한 글자는 ([(글, 가운데 x, 위 y)], 확대), 글꼴로 쓰는 큰 한글은 [(글자, 왼쪽, 위, 폭, 높이)]
SHOUTS = {
    'ko': {'shout-arrivederci': ([('아리베', 20, 10), ('데르치', 20, 21)], 1), 'shout-muda': [('무', 7, 9, 12, 11), ('다', 20, 13, 12, 13), ('아', 26, 27, 7, 7)],
           'shout-shibah': [('슈', 7, 10, 12, 11), ('밧', 19, 16, 13, 14)], 'shout-ubasha': ([('우', 11, 10), ('바', 20, 8), ('샤', 29, 12), ('아', 15, 21), ('아', 25, 23)], 1),
           'shout-gloria': ([('글로리', 20, 6), ('아의', 15, 16), ('몫', 29, 16), ('이다!', 20, 26)], 1), 'shout-ushaa': ([('샤아아', 20, 10), ('아아앗', 20, 21)], 1),
           'balloon-rest': ([('휴', 33, 2)], 1), 'balloon-giggle': ([('시', 12, 7), ('시', 20, 13), ('싯', 29, 18)], 1)},
    'en': {'shout-arrivederci': ([('ARRIVE', 20, 12), ('DERCI', 20, 21)], 1), 'shout-muda': ([('MUDAA', 20, 16)], 1), 'shout-shibah': ([('HA!', 20, 13)], 2), 'shout-ubasha': ([('UBA', 18, 11), ('SHAAA', 21, 20)], 1),
           'shout-gloria': ([('THIS IS', 20, 8), ('FOR', 20, 17), ('GLORIA!', 20, 26)], 1), 'shout-ushaa': ([('USHAA', 20, 12), ('AAAH', 20, 21)], 1),
           'shout-ora-1': ([('ORA', 26, 2 + 8 * i) for i in range(4)], 1), 'shout-ora-2': ([('ORA', 26, 2 + 8 * i) for i in range(4)], 1),
           'balloon-rest': ([('Zz', 33, 3)], 1), 'balloon-giggle': ([('HEH', 14, 8), ('HEH', 20, 16), ('HEH', 26, 24)], 1)}}


def roomy(im, line, ink, paper):
    """글자와 말풍선의 선 사이에 흰 점을 하나 둔다. 글자에 닿거나 걸친 선은 그만큼 밖으로 물린다"""
    im, (w, h) = im.copy(), im.size; p = im.load(); letters = {(x, y) for y in range(h) for x in range(w) if p[x, y][3]}
    beside = lambda dots, far: {(x + a, y + b) for x, y in dots for a in (-1, 0, 1) for b in (-1, 0, 1) if abs(a) + abs(b) <= far and 0 <= x + a < w and 0 <= y + b < h}
    inside = new = letters - line
    while new:
        new = beside(new, 1) - inside - line; inside = inside | new
    white = beside(letters, 2) - inside - letters
    for dots, colour in ((white, paper), (beside(white, 1) - white - inside - letters - line, ink)):
        for q in dots:
            p[q] = (*colour, 255)
    return im


def shout(size, text, lang, name, line=()):
    """line: 바탕 그림에 두른 선의 점들"""
    ink, paper = ((1, 0, 1), (255, 251, 240)) if name.startswith('balloon') else (INK, WHITE)
    plan = SHOUTS.get(lang, {}).get(name.replace('-small', ''))
    if lang == 'ko' and '-ora-' in name:                       # 원래처럼 세로로 세 줄
        mask = pixels(size, [(ch, 18 + 8 * i, (2, 10, 17, 25)[j]) for i, col in enumerate(text.split('/')) for j, ch in enumerate(col)], letters=TINY)
    elif plan is None:
        box = BOXES.get(name, BOXES['shout-ora' if '-ora-' in name else 'shout']); mask = fitted(size, [t.upper() for t in text.split('/')], box, NARROW, .8, 1.0).mask()
    else:
        mask = small(size, plan) if isinstance(plan, list) else pixels(size, *plan)
    return roomy(coloured(size, (mask, ink)), set(line), ink, paper)


def draw(r, lang):
    text = r.texts[lang]
    if r.kind == 'effect':
        import effects
        x, y, w, h = r.letters; return effects.draw(r.id, r.size, text, (x, y, x + w, y + h))
    if r.id.startswith('name-'):
        return name(r.size, text, lang)
    if r.id.startswith(('shout-', 'balloon-')):
        import pictures
        return shout(r.size, text, lang, r.id, [at for at, what in pictures.base(r).items() if len(what) == 3])
    if r.id.startswith('stamp-'):
        return stamp(r.size, text, lang, {'1': (6, 12, 7), '2': (79, 0, 0), '3': (165, 0, 0)}[r.id[-1]])
    return {'floor-word': floor_word, 'floor-unit': floor_unit, 'logo': logo, 'scrawl': scrawl, 'panel-scream': scream, 'panel-growth': growth, 'panel-retreat': retreat}[r.id](r.size, text, lang)


def show(folder, regions):
    """원래 그림과 언어마다의 그림을 나란히"""
    from PIL import Image
    import erase
    import pictures
    import tsv
    out = devenv.BUILD / 'lettering'; out.mkdir(parents=True, exist_ok=True); found = erase.find(folder, regions)
    for r in regions:
        if r.id in found:
            cells = [found[r.id], *(pictures.compose(found[r.id], r, lang) for lang in tsv.LANGS)]; k = 4 if r.size[0] <= 40 else 2 if r.size[0] < 340 else 1
            sheet = Image.new('RGB', ((r.size[0] * k + 4) * len(cells), r.size[1] * k + 4), (90, 90, 140))
            for i, c in enumerate(cells):
                sheet.paste(c.resize((c.width * k, c.height * k), Image.NEAREST), (i * (r.size[0] * k + 4) + 2, 2))
            sheet.save(out / f'{r.id}.png')
    print(f'{len(found)}개: {out}')


def main(argv=None):
    import pictures
    import tsv
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--show', metavar='그림 폴더'); ap.add_argument('id', nargs='*'); opt = ap.parse_args(argv)
    regions = [r for r in pictures.load() if not opt.id or r.id in opt.id]
    if opt.show:
        return show(opt.show, regions)
    for r in regions:
        for lang in tsv.LANGS:
            if r.texts[lang]:
                pictures.save_layer(draw(r, lang), r.texts[lang], lang, r.id)
    print(f'{len(regions)}개의 글자를 그렸다')


if __name__ == '__main__':
    devenv.use_venv()
    main()
