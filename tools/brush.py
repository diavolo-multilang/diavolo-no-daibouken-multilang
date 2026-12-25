"""붓으로 쓴 한글. 글꼴 없이 자모의 획으로 글자를 짠다. 효과음에 쓴다.
글자는 '칸'으로 짠다. 한 칸은 나란한 두 획의 가운데 사이다. 획이 많은 글자는 칸이 좁아지고, 붓도 그만큼 가늘어져서 획 사이가 메워지지 않는다."""
import math

LEAD, VOWEL, TAIL = 'ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ', 'ㅏㅐㅑㅒㅓㅔㅕㅖㅗㅘㅙㅚㅛㅜㅝㅞㅟㅠㅡㅢㅣ', ['', *'ㄱㄲㄳㄴㄵㄶㄷㄹㄺㄻㄼㄽㄾㄿㅀㅁㅂㅄㅅㅆㅇㅈㅊㅋㅌㅍㅎ']
DOUBLE = {'ㄲ': 'ㄱ', 'ㄸ': 'ㄷ', 'ㅃ': 'ㅂ', 'ㅆ': 'ㅅ', 'ㅉ': 'ㅈ'}
WIDE = {'ㄱ': 1.2, 'ㄴ': 1.2, 'ㄷ': 1.3, 'ㄹ': 1.4, 'ㅁ': 1.3, 'ㅂ': 1.2, 'ㅅ': 1.6, 'ㅇ': 1.4, 'ㅈ': 1.7, 'ㅊ': 1.7, 'ㅋ': 1.3, 'ㅌ': 1.4, 'ㅍ': 2.2, 'ㅎ': 1.6,
        'ㄲ': 2.5, 'ㄸ': 2.6, 'ㅃ': 3.1, 'ㅆ': 2.8, 'ㅉ': 3.0}                                         # 칸으로 잰 폭과 높이
TALL = {'ㄱ': 1.1, 'ㄴ': 1.0, 'ㄷ': 1.2, 'ㄹ': 2.0, 'ㅁ': 1.1, 'ㅂ': 1.7, 'ㅅ': 1.4, 'ㅇ': 1.3, 'ㅈ': 1.6, 'ㅊ': 2.3, 'ㅋ': 1.8, 'ㅌ': 1.9, 'ㅍ': 1.2, 'ㅎ': 2.9}
RING = [(.5 + .5 * math.sin(math.tau * i / 16), .5 - .5 * math.cos(math.tau * i / 16)) for i in range(17)]
STROKES = {                                                                                              # 1x1 네모 안의 획. 점을 쓰는 차례대로 잇는다
    'ㄱ': [[(0, 0), (1, 0), (.8, 1)]], 'ㄴ': [[(.05, 0), (0, 1), (1, .95)]], 'ㄷ': [[(0, 0), (1, 0)], [(.05, 0), (.05, 1), (1, .95)]], 'ㄹ': [[(0, 0), (1, 0), (.95, .5), (.05, .5), (0, 1), (1, 1)]],
    'ㅁ': [[(0, 0), (1, 0), (1, 1), (0, 1), (0, 0)]], 'ㅂ': [[(0, 0), (0, 1), (1, 1), (1, 0)], [(0, .45), (1, .45)]], 'ㅅ': [[(.55, 0), (.4, .5), (0, 1)], [(.5, .3), (1, 1)]], 'ㅇ': [RING],
    'ㅈ': [[(0, 0), (1, 0), (.5, .55), (0, 1)], [(.55, .5), (1, 1)]], 'ㅊ': [[(.4, 0), (.7, 0)], [(0, .32), (1, .32), (.5, .7), (0, 1)], [(.55, .65), (1, 1)]], 'ㅋ': [[(0, 0), (1, 0), (.8, 1)], [(0, .5), (.9, .45)]],
    'ㅌ': [[(0, 0), (1, 0)], [(.05, 0), (.05, 1), (1, .97)], [(.05, .5), (.95, .5)]], 'ㅍ': [[(0, 0), (1, 0)], [(.3, 0), (.34, 1)], [(.7, 0), (.66, 1)], [(0, 1), (1, 1)]],
    'ㅎ': [[(.35, 0), (.7, 0)], [(0, .3), (1, .3)], [(.08 + .84 * x, .58 + .42 * y) for x, y in RING]],
    '!': [[(.75, 0), (.4, .56)], [(.16, .96), (.12, 1)]], '?': [[(0, .16), (.3, 0), (.8, 0), (1, .22), (.5, .5), (.45, .68)], [(.42, .97), (.38, 1)]], '~': [[(0, .75), (.22, .1), (.45, .3), (.6, .75), (.78, .8), (1, .1)]], '―': [[(0, .5), (1, .5)]], '…': [[(.02, 1), (.05, 1)], [(.48, 1), (.51, 1)], [(.94, 1), (.97, 1)]]}
MARKS = '!?~―…'


def jamo(ch):
    """(첫소리, 가운뎃소리, 끝소리)"""
    n = ord(ch) - 0xAC00
    return (LEAD[n // 588], VOWEL[n // 28 % 21], TAIL[n % 28]) if 0 <= n < 11172 else ('', ch, '')


def placed(name, x, y, w, h):
    if name in DOUBLE:                                         # 쌍자음은 둘을 나란히
        half = (w - .95) / 2
        return placed(DOUBLE[name], x, y, half, h) + placed(DOUBLE[name], x + w - half, y, half, h)
    return [[(x + w * a, y + h * b) for a, b in line] for line in STROKES[name]]


def skeleton(ch):
    """글자의 뼈대: (획들, 폭, 높이). 단위는 칸"""
    first, vowel, last = jamo(ch)
    tall = lambda c: TALL[DOUBLE.get(c, c)]
    try:
        if not first and vowel != 'ㅣ':
            return STROKES[ch], 1, 1
        c, f = tall(first) if first else 0, tall(last) + .2 * (last in 'ㄱㄴ') if last else 0; wide = WIDE[first] if first else 0; out = []
        if vowel in 'ㅏㅐㅑㅓㅔㅕㅣ':                            # 옆에 붙는 모음
            arm = 0 if vowel == 'ㅣ' else .8; open_right = vowel in 'ㅏㅐㅑ'; stem = (wide + (.95 if open_right or not arm else arm + .75)) if first else 0
            w = stem + (arm if open_right else 0) + (.95 if vowel == 'ㅔ' else 0); high = c + .35 if last else max(c + .55, 2.1)
            if first:
                out += placed(first, 0, 0 if last else (high - c) * .35, wide, c)
            out.append([(stem, 0), (stem - .04, high)])
            if vowel in 'ㅐㅔ':
                out.append([(w, 0), (w - .04, high)])
            for at in {'ㅏ': (.45,), 'ㅐ': (.45,), 'ㅑ': (.3, .62), 'ㅓ': (.42,), 'ㅔ': (.42,), 'ㅕ': (.28, .6), 'ㅣ': ()}[vowel]:
                out.append([(stem, high * at), (stem + arm, high * at)] if open_right else [(stem - arm, high * at), (stem, high * at)])
            if last:
                span = max(WIDE[last], .72 * w); out += placed(last, w - span if last in 'ㄱㅋ' else (w - span) * .6, c + 1, span, f); high = c + 1 + f
            return out, w, high
        if vowel in 'ㅗㅛㅜㅠㅡ':                                # 아래에 붙는 모음
            w = max(2.2, wide + .3); out += placed(first, (w - wide) / 2, 0, wide, c)
            if vowel in 'ㅗㅛ':
                bar = c + 1.15; out += [[(w * at, c + .55), (w * at, bar)] for at in ((.5,) if vowel == 'ㅗ' else (.3, .7))]; low = bar
            else:
                bar = c + .95; low = bar + (0 if vowel == 'ㅡ' else .55 if last else .95); out += [[(w * at, bar), (w * at - .03, low)] for at in {'ㅜ': (.5,), 'ㅠ': (.3, .7), 'ㅡ': ()}[vowel]]
            out.append([(0, bar), (w, bar)])
            if last:
                top = max(bar + 1, low + .75); span = max(WIDE[last], .7 * w); out += placed(last, (w - span) / 2, top, span, f); low = top + f
            return out, w, low
        if vowel in 'ㅘㅝㅟㅢ':                                  # 아래와 옆에
            left = max(wide, 1.7); out += placed(first, (left - wide) / 2, 0, wide, c)
            if vowel == 'ㅘ':
                bar = c + 1.1; low = bar + .3; out += [[(left * .48, c + .55), (left * .48, bar)]]
            else:
                bar = c + .95; low = bar + (.3 if vowel == 'ㅢ' else .9)
                if vowel != 'ㅢ':
                    out.append([(left * .5, bar), (left * .5 - .1, low)])
            out.append([(-.1, bar + .05), (left + .1, bar - .05)]); arm = .8 if vowel == 'ㅘ' else 0; stem = left + .95
            out.append([(stem, 0), (stem - .04, low)])
            if vowel == 'ㅘ':
                out.append([(stem, low * .42), (stem + arm, low * .42)])
            if vowel == 'ㅝ':
                out.append([(stem - .7, low * .8), (stem, low * .8)])
            w = stem + arm
            if last:
                span = max(WIDE[last], .7 * w); out += placed(last, (w - span) * .6, low + .7, span, f); low += .7 + f
            return out, w, low
    except KeyError:
        pass
    raise ValueError(f'「{ch}」의 획이 없다. tools/brush.py에 더해야 한다')


def polygons(ch, cx, cy, w, h, pen=3.0, slant=.2, rise=.12, dense=.6, taper=.5):
    """(cx, cy)를 가운데로 하는 w x h 네모에 채운 글자. 기울이면 네모보다 조금 넓어진다. dense: 칸에서 붓이 차지할 수 있는 몫, taper: 획의 끝이 가늘어지는 정도"""
    lines, across, down = skeleton(ch); mark = ch in MARKS
    if not mark:
        pen = min([pen] + [dense * size / (n + dense) for size, n in ((w, across), (h, down)) if n > 1])
    xs, ys = [x for line in lines for x, _ in line], [y for line in lines for _, y in line]; x0, y0 = min(xs), min(ys); sx, sy = max(xs) - x0 or 1, max(ys) - y0 or 1
    put = lambda x, y: ((x - x0) / sx * (w - pen) + pen / 2 if max(xs) > x0 else w / 2, (y - y0) / sy * (h - pen) + pen / 2 if max(ys) > y0 else h / 2)
    lean = lambda x, y: (cx + x - w / 2 + slant * (h / 2 - y), cy + y - h / 2 - rise * (x - w / 2))
    out = []
    for line in lines:
        at = [lean(*put(*p)) for p in line]; out += brushed(at, pen, taper if len(line) < 9 else 0)
    return out


def brushed(at, pen, taper=.5):
    """점들을 잇는 획. 처음이 굵고 끝으로 갈수록 가늘다"""
    out, steps = [], [math.dist(a, b) for a, b in zip(at, at[1:])]; whole, gone = sum(steps) or 1, 0
    thick = lambda d: pen * (1 + taper * .35 - taper * d / whole)
    for i, ((ax, ay), (bx, by), step) in enumerate(zip(at, at[1:], steps)):
        if not step:
            continue
        ux, uy = (bx - ax) / step, (by - ay) / step; a, b = thick(gone) / 2, thick(gone + step) / 2; gone += step
        ax, ay, bx, by = ax - ux * a * .9, ay - uy * a * .9, bx + ux * b * .9, by + uy * b * .9          # 끝과 모서리를 네모지게
        out.append([(ax - uy * a, ay + ux * a), (ax + uy * a, ay - ux * a), (bx + uy * b, by - ux * b), (bx - uy * b, by + ux * b)])
    return out
