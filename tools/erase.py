"""그림에서 원래 글자를 지우고, 그 자리를 같은 네모의 어느 점으로 메울지 정한다. 테두리가 없는 말풍선에는 검은 선을 두른다.
    python tools/erase.py <그림 폴더> [id…]
translations/pictures/base/<id>.png를 만든다. 자리만 적으므로 게임의 그림은 들어가지 않는다.
게임에서 꺼낸 그림(PNG)이 있어야 하고, 폴더 안에서 표의 크기와 내용이 맞는 것을 스스로 찾는다. 한 번 만들어 두었으니 게임이 바뀌지 않는 한 다시 돌릴 일이 없다."""
import sys
from pathlib import Path
from typing import NamedTuple

import devenv

R = 4                                  # 닮은 조각을 찾을 때 견주는 범위. 가로세로 9점
AROUND = ((1, 0), (-1, 0), (0, 1), (0, -1))


# ---- 지울 점 찾기. 모두 (x, y)의 집합을 돌려준다
def painted(im, colours, box):
    """그 색으로 된 점"""
    p, (x0, y0, x1, y1) = im.load(), box
    return {(x, y) for y in range(y0, y1) for x in range(x0, x1) if p[x, y] in colours}


def written(im, colours):
    """말풍선 안의 글자. 색이 같은 테두리는 바깥(투명한 곳이나 네모의 가장자리)에 닿아 있으므로 거기서 이어지는 점은 뺀다"""
    p, w, h = im.load(), im.width, im.height; dots = painted(im, colours, (0, 0, w, h)); beside = lambda x, y: [(x + a, y + b) for a in (-1, 0, 1) for b in (-1, 0, 1)]
    line = {(x, y) for x, y in dots if any(not (0 <= a < w and 0 <= b < h) or p[a, b] == (0, 0, 0) for a, b in beside(x, y))}; todo = list(line)
    while todo:
        new = {q for q in beside(*todo.pop()) if q in dots} - line; line |= new; todo += new
    return dots - line


def outlined(im, boxes, ink, line, width=2):
    """ink 색 글자와, 그 둘레 width 점 안의 line 색 테두리"""
    p, holes = im.load(), set().union(*(painted(im, ink, b) for b in boxes))
    for _ in range(width):
        holes |= {q for x, y in holes for q in ((x + a, y + b) for a in (-1, 0, 1) for b in (-1, 0, 1)) if 0 <= q[0] < im.width and 0 <= q[1] < im.height and p[q] in line}
    return holes


def wider(im, holes):
    """둘레를 한 점 넓힌다. 글자와 바탕이 섞인 점까지 지운다"""
    return {(x + a, y + b) for x, y in holes for a in (-1, 0, 1) for b in (-1, 0, 1) if 0 <= x + a < im.width and 0 <= y + b < im.height}


def enclosed(im, boxes, line):
    """line 색 테두리와, 테두리에 둘러싸여 네모의 가장자리에서 닿지 않는 점"""
    p, holes = im.load(), set()
    for x0, y0, x1, y1 in boxes:
        edge = [(x, y) for x in range(x0, x1) for y in (y0, y1 - 1)] + [(x, y) for y in range(y0, y1) for x in (x0, x1 - 1)]
        out = {q for q in edge if p[q] != line}; todo = list(out)
        while todo:
            x, y = todo.pop()
            for q in ((x + a, y + b) for a, b in AROUND):
                if x0 <= q[0] < x1 and y0 <= q[1] < y1 and q not in out and p[q] != line:
                    out.add(q); todo.append(q)
        holes |= {(x, y) for y in range(y0, y1) for x in range(x0, x1)} - out
    return holes


def around_stamp(im, holes):
    """도장의 둥근 테두리 바깥에 있는 것만"""
    return {(x, y) for x, y in holes if y < 32 and (x - 49.5) ** 2 + (y - 49.5) ** 2 > 35.5 ** 2}


# ---- 메울 자리 찾기. {지울 점: 가져올 점}
def nearest(im, holes, ways=AROUND):
    """ways 방향으로 가장 가까운, 지우지 않는 점"""
    out = {}
    for x, y in holes:
        found = []
        for a, b in ways:
            n = 1
            while (x + a * n, y + b * n) in holes:
                n += 1
            q = x + a * n, y + b * n
            if 0 <= q[0] < im.width and 0 <= q[1] < im.height:
                found.append((n, q))
        out[x, y] = min(found)[1]
    return out


def patches(im, holes, box, reach, avoid=()):
    """가장자리부터 안쪽으로, 둘레가 가장 닮은 조각을 box 안에서 찾아 잇는다. 줄무늬나 나뭇결이 이어진다. avoid의 점은 가져오지 않는다"""
    from PIL import Image, ImageChops, ImageMath
    grey = im.convert('L'); first, px, (w, h) = grey.copy(), grey.load(), im.size
    known = Image.new('L', im.size, 255); kn = known.load()
    for q in holes:
        kn[q] = 0
    whole = known.copy()
    for q in avoid:
        whole.putpixel(q, 0)
    usable = whole.copy()                                      # 조각 전체가 남아 있는 한가운데만 가져올 수 있다
    for a in range(-R, R + 1):
        for b in range(-R, R + 1):
            usable = ImageChops.darker(usable, ImageChops.offset(whole, a, b))
    inside = Image.new('L', im.size); inside.paste(255, (box[0] + R, box[1] + R, box[2] - R, box[3] - R))
    never = ImageChops.invert(ImageChops.multiply(usable, inside)).convert('I').point(lambda v: v * 4000)
    left, trust, out = set(holes), {}, {}
    around = lambda x, y: [(x + a, y + b) for b in range(-R, R + 1) for a in range(-R, R + 1) if 0 <= x + a < w and 0 <= y + b < h]
    sure = lambda q: trust.get(q, 1.0) if kn[q] else 0
    at_edge = lambda x, y: any(0 <= x + a < w and 0 <= y + b < h and kn[x + a, y + b] for a, b in AROUND)
    differences = [bytes(abs(i - v) for i in range(256)) for v in range(256)]

    def rank(x, y):
        """남아 있는 이웃이 많고, 옆에서 밝기가 갑자기 바뀌는(선이 이어질) 자리부터"""
        near = around(x, y); step = 0
        for a, b in AROUND:
            for c in (-1, 1):
                p, q = (x + a, y + b), (x + a + b * c, y + b + a * c)
                if all(0 <= i < w and 0 <= j < h and kn[i, j] for i, j in (p, q)):
                    step = max(step, abs(px[p] - px[q]))
        return sum(map(sure, near)) / len(near) * (step / 255 + .08)
    edge = {q: rank(*q) for q in left if at_edge(*q)}
    while left:
        x, y = max(edge, key=lambda q: (edge[q], -q[1], -q[0]))
        x0, y0, x1, y1 = max(box[0], x - reach), max(box[1], y - reach), min(box[2], x + reach + 1), min(box[3], y + reach + 1)
        total = never.crop((x0, y0, x1, y1))
        for i, j in around(x, y):
            if kn[i, j]:
                part = first.crop((x0 + i - x, y0 + j - y, x1 + i - x, y1 + j - y)).point(differences[px[i, j]])
                total = ImageMath.lambda_eval(lambda v: v['t'] + v['p'], t=total, p=part)
        low = total.getextrema()[0]
        spots = [(i % (x1 - x0) + x0, i // (x1 - x0) + y0) for i, v in enumerate(memoryview(total.tobytes()).cast('i')) if v == low]
        sx, sy = min(spots, key=lambda s: (abs(s[0] - x) + abs(s[1] - y), s))
        near = around(x, y); base = sum(map(sure, near)) / len(near); done = [q for q in near if q in left]
        for q in done:
            out[q] = q[0] - x + sx, q[1] - y + sy
            px[q] = first.getpixel(out[q]); trust[q] = base; left.discard(q); edge.pop(q, None)
        for q in done:
            kn[q] = 255
        for q in {n for q in done for n in around(*q)} & left:
            if at_edge(*q):
                edge[q] = rank(*q)
    return out


class Recipe(NamedTuple):
    holes: object                      # (그림) → 지울 점
    fill: object                       # (그림, 지울 점) → 메울 자리


WHITE, INK, SOFT_INK, PALE, OUT = (255, 255, 255), (1, 1, 1), (1, 0, 1), (223, 223, 223), (0, 0, 0)
LOGO = {(255, 159, 0), (249, 143, 0), (213, 120, 0), (172, 99, 11), (158, 87, 5), (139, 75, 6), (118, 61, 1)}     # 글자와 그림자
BURNT, SINGED = {(6, 12, 7), (27, 25, 16), (54, 37, 21), (114, 60, 3)}, {(123, 76, 35), (124, 71, 23)}            # 나무에 찍은 도장과 그 가장자리
ALL = (0, 0, 40, 40)


def growth(im, holes):
    """사람의 그림에 걸친 글자만 닮은 조각으로 잇고, 나머지는 단색이다"""
    over = {q for q in holes if q[0] >= 238 and q[1] < 190}
    return nearest(im, holes) | patches(im, over, (225, 40, 340, 190), 60, {(x, y) for x, y in holes if (x, y) not in over})


def lined(recipe, ink):
    """테두리가 없는 말풍선에 선을 두른다. 말풍선의 바로 바깥 점이고, 말풍선이 네모의 가장자리에 닿은 곳에서는 그 점이다"""
    def fill(im, holes):
        p, (w, h) = im.load(), im.size; inside = holes | {(x, y) for x in range(w) for y in range(h) if p[x, y] != OUT}
        line = {(x + a, y + b) for x, y in inside for a, b in AROUND if 0 <= x + a < w and 0 <= y + b < h} - inside | {(x, y) for x, y in inside if x in (0, w - 1) or y in (0, h - 1)}
        return recipe.fill(im, holes) | dict.fromkeys(line, ink)
    return recipe._replace(fill=fill)


glowing = Recipe(lambda im: around_stamp(im, {(x, y) for x in range(90) for y in range(32) if im.getpixel((x, y)) != OUT}), nearest)
shout = Recipe(lambda im: painted(im, {INK}, ALL), nearest)          # 말풍선의 글자는 색이 따로 정해져 있다
balloon = Recipe(lambda im: painted(im, {SOFT_INK}, ALL), nearest)
RECIPES = {
    'logo': Recipe(lambda im: wider(im, painted(im, LOGO, (120, 86, 302, 197))), lambda im, h: patches(im, h, (40, 88, 300, 195), 90)),
    'stamp-1': Recipe(lambda im: around_stamp(im, wider(im, painted(im, BURNT, (0, 0, 90, 32)))), lambda im, h: patches(im, h, (0, 0, 90, 83), 90, painted(im, BURNT, (0, 0, 90, 83)))),
    'stamp-2': glowing, 'stamp-3': glowing,
    'panel-scream': Recipe(lambda im: outlined(im, [(270, 70, 305, 192), (250, 80, 282, 212), (243, 155, 262, 310)], {INK}, {PALE}), lambda im, h: patches(im, h, (205, 0, 330, 340), 50)),
    'panel-growth': Recipe(lambda im: enclosed(im, [(160, 112, 267, 306)], WHITE), growth),
    'panel-retreat': Recipe(lambda im: outlined(im, [(142, 17, 340, 36), (76, 186, 334, 211)], {(9, 9, 9)}, {WHITE}), lambda im, h: patches(im, h, (60, 0, 340, 340), 60)),
    **{f'shout-{n}': lined(shout, INK) for n in ('arrivederci', 'muda', 'shibah', 'ubasha', 'gloria', 'ushaa')},
    **{f'shout-ora-{n}': Recipe(lambda im: written(im, {INK}), nearest) for n in (1, 2)},                # 이 둘은 말풍선에 테두리가 있다
    'shout-muda-small': lined(Recipe(lambda im: enclosed(im, [ALL], WHITE) - painted(im, {WHITE}, ALL), nearest), INK),      # 원래 글자는 뒤가 비쳐 보인다
    'balloon-rest': Recipe(lambda im: written(im, {SOFT_INK}), nearest), 'balloon-giggle': lined(balloon, SOFT_INK),
}


def find(folder, regions):
    """표의 네모마다 그 내용. 크기와 확인값으로 찾는다"""
    from PIL import Image
    import pictures
    out, sheets = {}, {r.sheet for r in regions}
    for path in sorted(p for p in Path(folder).rglob('*') if p.suffix.lower() == '.png'):
        with Image.open(path) as im:
            if im.size not in sheets:
                continue
            im = im.convert('RGB')
        for r in regions:
            for x, y in r.at if im.size == r.sheet and r.id not in out else ():
                square = im.crop((x, y, x + r.size[0], y + r.size[1]))
                if pictures.picture_sum(square) in r.sums:
                    out[r.id] = square; break
    return out


def main(folder, *names):
    import pictures
    regions = [r for r in pictures.load() if r.base == 'map' and (not names or r.id in names)]
    found = find(folder, regions)
    for r in regions:
        if r.id not in found:
            print(r.id, '그림을 찾지 못함'); continue
        im = found[r.id]; recipe = RECIPES[r.id]; holes = recipe.holes(im); sources = recipe.fill(im, holes)
        pictures.save_base(r.size, sources, r.id); print(r.id, len(holes), '점')


if __name__ == '__main__':
    devenv.use_venv()
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    main(*sys.argv[1:])
