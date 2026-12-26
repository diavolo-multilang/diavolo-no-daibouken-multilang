"""그림 속의 글자와 효과음: 표의 네모를 게임 안에서 모두 그려 보아 계산한 그림과 한 점도 다르지 않은지, 창 크기를 바꾸거나 크게 늘려 그려도 맞는지,
효과음만 원래 글자로 두거나 일본어로 돌아오면 원본과 같은지, 게임이 스스로 그리는 타이틀과 던전 입장 화면에도 나오는지"""
import re
import struct
import sys
import threading
import time

from PIL import Image

from harness import ROOT, Check, Game, available, devenv, k32, parallel
import analyze
import pictures

check = Check()
SCREEN = (420, 340)
FLIP = rb'\x51\xe8....\x6a\xfe\xe8....\x83\xc4\x04\x6a\x00\xff\x35....\x6a\x00\x6a\x00\xe8....()\xe8....\x6a\x00\xe8'      # 그린 화면을 창에 내보내는 함수. ()가 ScreenFlip을 부르는 자리
ENEMY = b'data\\enemy_image\\img_enemy_b%d.PNG'                  # 적의 그림. 그 가운데 글자가 든 것의 번호
ENEMIES = 9, 10, 17
LOAD = rb'\x68%s.{0,16}?\x6a\x32\x50\xe8....\x8d.{2,6}?\x6a\x00\x50()\xe8'      # 적의 그림의 이름을 만들고 그 이름으로 그림을 읽는 자리
SAVE = {p.name: p for p in devenv.SAVES.glob('0*.dat')}


class Painter:
    """게임이 화면을 내보내기 직전에 게임의 함수를 부른다: 그림의 네모를 화면에 얹거나 적의 그림을 읽는다. 게임이 부르는 함수를 그대로 부르므로 로더를 거친다"""
    def __init__(self, g):
        self.g = g; exe = analyze.Exe(g.dir / 'diavo.exe'); va, size, raw, stored = exe.sections['.text']; text = exe.b[raw:raw + min(size, stored)]
        patterns = (ROOT / 'loader/src/patterns.h').read_text(encoding='utf-8')
        shape = lambda name: b''.join(b'.' if h == '??' else re.escape(bytes.fromhex(h)) for h in re.search(rf'PATTERN_{name} "(.+?)"', patterns)[1].split())
        self.draw, self.stretch, self.release = (va + re.search(shape(name), text, re.S).start() for name in ('DRAW_RECT', 'DRAW_EXTEND', 'FREE_HANDLE'))
        target = lambda at: at + 5 + struct.unpack_from('<i', text, at - va + 1)[0]; only = lambda shape: {target(va + m.start(1)) for m in re.finditer(shape, text, re.S)}
        flip, = only(FLIP); assert text[flip - va] == 0xe9                                                                       # ScreenFlip은 jmp 하나뿐이다
        name = exe.b.index(ENEMY); at, size, raw, _ = exe.sections['.rdata']; self.load, = only(LOAD % re.escape(struct.pack('<I', exe.base + at + name - raw)))
        room = k32.VirtualAllocEx(g.pi.process, None, 0x8000, 0x3000, 0x40); self.count, self.once, self.name, self.list = room + 0x200, room + 0x204, room + 0x208, room + 0x300
        address = lambda n: struct.pack('<I', n)
        # 목록의 한 칸은 함수, 인자 열 개, 돌려받은 값이다. 모두 부르고, once면 목록을 비운다
        code = b'\x60\xbe' + address(self.list) + b'\x8b\x3d' + address(self.count) + bytes.fromhex('85ff 7416 6a0a59 ff348e e2fb ff16 89462c 83c428 83c630 4f ebe6')
        code += b'\x80\x3d' + address(self.once) + b'\0\x74\x07\x83\x25' + address(self.count) + b'\0\x61\xe9'
        g.write_at(room, code + struct.pack('<i', g.base + target(flip) - (room + len(code) + 4))); g.write_at(g.base + flip + 1, struct.pack('<i', room - (g.base + flip + 5)))
        # 게임이 그림 번호를 넣어 둔 변수: DrawRectGraph를 부르기 전에 push하는 것. 나란한 변수 셋 가운데 하나를 골라 쓰는 곳도 있다
        places = {struct.unpack('<I', p.group(2))[0] + k for m in re.finditer(rb'\xe8(....)', text, re.S) if va + m.end() + struct.unpack('<i', m.group(1))[0] == self.draw
                  for p in re.finditer(rb'(?=\xff(\x35|\x34\x85)(....))', text[max(0, m.start() - 40):m.start()], re.S) for k in ((0,) if p.group(1) == b'\x35' else (0, 4, 8))}
        self.graphs = sorted({g.u32(p - exe.base) for p in places if exe.inside('.data', p - exe.base)} - {0, 0xffffffff})

    def paint(self, tiles, zoom=1):
        """[(그림 번호, 그림 안의 자리, 크기)] → 화면에서 찍은 네모들. 여러 화면에 나누어 그린다. zoom을 주면 게임이 크게 그릴 때처럼 늘려 그린다"""
        out, page, boxes, x, y, low = [], [], [], 0, 0, 0
        for graph, (sx, sy), (w, h) in [*tiles, (None, (0, 0), SCREEN)]:
            right, bottom = x + w * zoom, y + h * zoom
            if right > SCREEN[0]:
                x, y = 0, y + low; low = 0; right, bottom = w * zoom, y + h * zoom
            if bottom > SCREEN[1] or graph is None:
                out += self._shoot(page, boxes); page, boxes, x, y, low = [], [], 0, 0, 0; right, bottom = w * zoom, h * zoom
            page.append((self.draw, x, y, sx, sy, w, h, graph) if zoom == 1 else (self.stretch, x, y, right, bottom, sx, sy, w, h, graph)); boxes.append((x, y, right, bottom))      # 투명색 없이, 뒤집지 않고
            x = right; low = max(low, h * zoom)
        return out

    def _shoot(self, page, boxes):
        if not page:
            return []
        self._run(page, once=False); im = self.g.shot().resize(SCREEN, Image.NEAREST); self.g.write_at(self.count, bytes(4))
        return [im.crop(box) for box in boxes]

    def _run(self, calls, once):
        g = self.g; g.write_at(self.count, bytes(4)); self._frames()
        g.write_at(self.list, b''.join(struct.pack('<12I', g.base + f, *[n & 0xffffffff for n in args], *[0] * (11 - len(args))) for f, *args in calls))
        g.write_at(self.once, bytes([once])); g.write_at(self.count, struct.pack('<I', len(calls))); self._frames()

    def _frames(self):
        n = self.g.frames(); assert self.g.wait(lambda: self.g.frames() > n + 2, 5, 0.005), '화면이 멈췄다'

    def enemy(self, n):
        """적의 그림은 그 적이 나올 때 읽는다. 같은 함수로 읽어 그림 번호를 얻는다"""
        self.g.write_at(self.name, ENEMY.replace(b'%d', b'%d' % n) + b'\0'); self._run([(self.load, self.name, 0)], once=True)
        return struct.unpack('<I', self.g.read_at(self.list + 44, 4))[0]

    def free(self, graph):
        self._run([(self.release, graph)], once=True)

    def sheets(self, regions):
        """표에 있는 큰 그림의 크기마다 그림 번호들. 크기가 같은 그림이 여럿일 수 있다. 작은 네모를 셋까지 모든 그림에서 그려 보고 내용으로 알아낸다"""
        few, out = {}, {}
        for r in sorted(regions, key=lambda r: r.size[0] * r.size[1]):
            few.setdefault(r.sheet, []).append(r)
        tiles = [(r, n) for same in few.values() for r in same[:3] for n in self.graphs]
        for (r, n), im in zip(tiles, self.paint([(n, r.at[0], r.size) for r, n in tiles])):
            if pictures.picture_sum(im) in r.sums:
                out.setdefault(r.sheet, set()).add(n)
        return out


def off(a, b):
    """다른 점의 수"""
    a, b = a.convert('RGB').tobytes(), b.convert('RGB').tobytes()
    return 0 if a == b else sum(a[i:i + 3] != b[i:i + 3] for i in range(0, len(a), 3))


def open_line(im):
    """말풍선의 밝은 점 가운데 투명한 곳이나 네모 밖에 맞닿은 것. 검은 선이 끊긴 자리다"""
    p, (w, h) = im.load(), im.size
    return [(x, y) for y in range(h) for x in range(w) if sum(p[x, y]) > 600 and any(not (0 <= a < w and 0 <= b < h) or p[a, b] == (0, 0, 0) for a, b in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)))]


def every_region(build):
    regions = pictures.load(); optional = {lang for lang in pictures.tsv.LANGS if any(r.kind == 'effect' and r.texts[lang] for r in regions)}      # 효과음을 고를 수 있는 언어
    with Game(build, 'pictures', prepare=lambda d: (d / 'diavo_lang' / 'settings.ini').write_text('[loader]\nlanguage=ja\n')) as g:
        g.start().wait_menu(); p = Painter(g); p.graphs += [p.enemy(n) for n in ENEMIES]; sheets = p.sheets(regions); wanted = {r.sheet for r in regions}
        check(set(sheets) == wanted, f'-{build} 표의 큰 그림의 크기 {len(wanted)}가지를 모두 게임 안에서 찾는다: 그림 {sum(map(len, sheets.values()))}장 (없는 것: {wanted - set(sheets)})')
        tiles = [(r, at, n) for r in regions for at in r.at for n in sorted(sheets.get(r.sheet, ()))]; paint = lambda: p.paint([(n, at, r.size) for r, at, n in tiles])
        known = [pictures.picture_sum(im) in r.sums for (r, _, _), im in zip(tiles, paint())]; tiles = [t for t, k in zip(tiles, known) if k]; japanese = paint()
        lost = sorted({(r.id, at) for r in regions for at in r.at} - {(r.id, at) for r, at, _ in tiles})
        missing = [('name-hidden-iron-prison', (980, 1000))] if build == '03' else []
        missing += [] if build == 'run' else [('fx-bogoa', (960, 2720)), ('fx-gaon-2', (960, 2760))]      # 0.16-12에만 있는 효과음
        check(lost == sorted(missing), f'-{build} 일본어: 표의 {sum(len(r.at) for r in regions)}곳을 {len(tiles)}번 찾는다 (이 판에 없는 곳: {lost})')

        made = {}
        for lang in pictures.tsv.LANGS:
            for (r, _, _), a in zip(tiles, japanese):
                if (r.id, lang) not in made:
                    made[r.id, lang] = pictures.compose(a, r, lang) if r.texts[lang] else a

        gaps = {(name, lang): open_line(im)[:3] for (name, lang), im in made.items() if name.startswith(('shout-', 'balloon-'))}
        check(len(gaps) > 20 and not any(gaps.values()), f'-{build} 말풍선 {len(gaps)}개에 검은 선이 끊기지 않고 둘러져 있다 {[k for k, v in gaps.items() if v][:4]}')

        def same(lang, label, effects=True, zoom=1):
            """effects: 효과음을 옮긴 글자로 두었는지"""
            wrong, touched, changed = [], 0, 0; some = [(t, a) for t, a in zip(tiles, japanese) if t[0].size[0] * zoom <= SCREEN[0]]
            for ((r, _, _), a), b in zip(some, p.paint([(n, at, r.size) for (r, at, n), _ in some], zoom)):
                ours = lang != 'ja' and (effects or r.kind == 'text'); want = made[r.id, lang] if ours else a
                if zoom > 1:
                    want, a = (im.resize(b.size, Image.NEAREST) for im in (want, a))
                n = off(b, want); touched += off(a, b) > 0; changed += ours and bool(r.texts[lang])
                if n:
                    wrong.append((r.id, n))
            check(not wrong and touched == changed, f'-{build} {label}: 원본과 다른 네모 {touched}곳, 계산한 그림과 어긋난 곳 {wrong[:6]}')

        for lang in pictures.tsv.LANGS:
            g.speak(lang); g.window_size(); same(lang, f'{lang}, 작은 창'); g.window_size(); same(lang, f'{lang}, 큰 창'); same(lang, f'{lang}, 두 배로 늘려 그릴 때', zoom=2)
            if lang in optional:
                g.toggle_effects(); same(lang, f'{lang}, 효과음은 일본어', effects=False); g.toggle_effects(); same(lang, f'{lang}, 효과음도 다시 {lang}')
        g.speak('ko'); n = p.graphs[-1]; p.free(n); p.graphs[-1] = again = p.enemy(ENEMIES[-1]); tiles, japanese = zip(*[((r, at, again if m == n else m), im) for (r, at, m), im in zip(tiles, japanese)])
        same('ko', '적의 그림을 지웠다가 다시 읽은 뒤')
        g.speak('ja'); same('ja', '다시 일본어')
        check(g.quit() == 0, f'-{build} 정상으로 끝난다')


def drawn(regions, name, lang, at, im):
    """우리가 칠한 점 가운데 화면의 그 자리에 그대로 보이는 것의 비율"""
    r = next(r for r in regions if r.id == name); im = im.resize(SCREEN, Image.NEAREST).load(); w = r.size[0]
    dots = [(at[0] + i % w, at[1] + i // w, c) for i, c in enumerate(pictures.steps(r, lang)) if c and c[0] != 'from' and any(c)][::5]
    return sum(im[x, y] == tuple(c) for x, y, c in dots) / len(dots)


def on_its_own(job):
    """게임이 스스로 그리는 화면"""
    build, lang = job; regions = pictures.load(); saves = SAVE if build == '10' else None
    with Game(build, f'pictures-{lang}', saves=saves, prepare=lambda d: (d / 'diavo_lang' / 'settings.ini').write_text(f'[loader]\nlanguage={lang}\n')) as g:
        def seen():
            try:
                return drawn(regions, 'logo', lang, (0, 0), g.shot(f'pictures-title-{build}-{lang}'))
            except OSError:             # 창이 아직 뜨는 중이다
                return 0
        g.start(); check(g.wait(lambda: seen() > 0.98, 25, 0.1), f'-{build} {lang}: 타이틀의 로고')
        if not saves:
            return
        g.wait_menu(); g.offline(); film, over = [], threading.Event()

        def shoot():
            while not over.is_set():
                film.append(g.shot())
        t = threading.Thread(target=shoot); t.start(); g.begin(); time.sleep(0.5); over.set(); t.join()
        best = {name: max(drawn(regions, name, lang, at, im) for im in film) for name, at in (('name-diavolo-trial', (0, 100)), ('floor-word', (90, 160)), ('floor-unit', (220, 160)))}
        check(min(best.values()) > 0.98, f'-{build} {lang}: 던전 입장 화면의 이름과 층 {[round(v, 2) for v in best.values()]}')


jobs = [(every_region, b) for b in ('10', '03', 'run') if available(b)] + [(on_its_own, (b, lang)) for b in ('10', '03', 'run') if available(b) for lang in pictures.tsv.LANGS]
if not jobs:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(lambda j: j[0](j[1]), jobs)
check.done()
