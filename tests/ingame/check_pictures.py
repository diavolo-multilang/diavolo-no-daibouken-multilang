"""그림 속의 글자: 표의 네모를 게임 안에서 모두 그려 보아 계산한 그림과 한 점도 다르지 않은지, 창 크기를 바꾸거나 일본어로 돌아와도 맞는지,
게임이 스스로 그리는 타이틀과 던전 입장 화면에도 나오는지"""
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
SAVE = {p.name: p for p in devenv.SAVES.glob('0*.dat')}


class Painter:
    """게임이 화면을 내보내기 직전에 그림의 네모를 화면에 얹는다. 게임이 부르는 DrawRectGraph를 그대로 부르므로 로더를 거친다"""
    def __init__(self, g):
        self.g = g; exe = analyze.Exe(g.dir / 'diavo.exe'); va, size, raw, stored = exe.sections['.text']; text = exe.b[raw:raw + min(size, stored)]
        shape = next(line for line in (ROOT / 'loader/src/patterns.h').read_text(encoding='utf-8').splitlines() if 'PATTERN_DRAW_RECT ' in line).split('"')[1]
        draw = va + re.search(b''.join(b'.' if h == '??' else re.escape(bytes.fromhex(h)) for h in shape.split()), text, re.S).start()
        target = lambda at: at + 5 + struct.unpack_from('<i', text, at - va + 1)[0]
        flip, = {target(va + m.start(1)) for m in re.finditer(FLIP, text, re.S)}; assert text[flip - va] == 0xe9                   # ScreenFlip은 jmp 하나뿐이다
        room = k32.VirtualAllocEx(g.pi.process, None, 0x2000, 0x3000, 0x40); self.count, self.list = room + 0x200, room + 0x210
        far = lambda code, to: code + struct.pack('<i', to - (room + len(code) + 4))
        code = b'\x60\xbe' + struct.pack('<I', self.list) + b'\x8b\x3d' + struct.pack('<I', self.count) + b'\x85\xff\x74\x28'      # pushad; esi = 목록; edi = 개수; 0이면 끝
        code = far(code + bytes.fromhex('6a00 6a00 6a00 ff7618 ff7614 ff7610 ff760c ff7608 ff7604 ff36 e8'), g.base + draw)         # 투명색 없이, 뒤집지 않고
        code = far(code + bytes.fromhex('83c428 83c61c 4f ebd4 61 e9'), g.base + target(flip))
        g.write_at(room, code); g.write_at(g.base + flip + 1, struct.pack('<i', room - (g.base + flip + 5)))
        # 게임이 그림 번호를 넣어 둔 변수: DrawRectGraph를 부르기 전에 push하는 것
        places = {struct.unpack('<I', p.group(1))[0] for m in re.finditer(rb'\xe8(....)', text, re.S) if va + m.end() + struct.unpack('<i', m.group(1))[0] == draw
                  for p in re.finditer(rb'(?=\xff\x35(....))', text[max(0, m.start() - 40):m.start()], re.S)}
        self.graphs = sorted({g.u32(p - exe.base) for p in places if exe.inside('.data', p - exe.base)} - {0, 0xffffffff})

    def paint(self, tiles):
        """[(그림 번호, 그림 안의 자리, 크기)] → 화면에서 찍은 네모들. 여러 화면에 나누어 그린다"""
        out, page, x, y, low = [], [], 0, 0, 0
        for graph, (sx, sy), (w, h) in [*tiles, (None, (0, 0), SCREEN)]:
            if x + w > SCREEN[0]:
                x, y = 0, y + low; low = 0
            if y + h > SCREEN[1] or graph is None:
                out += self._shoot(page); page, x, y, low = [], 0, 0, 0
            page.append((x, y, sx, sy, w, h, graph)); x += w; low = max(low, h)
        return out

    def _shoot(self, page):
        if not page:
            return []
        g = self.g; g.write_at(self.count, bytes(4)); self._frames()
        g.write_at(self.list, b''.join(struct.pack('<6iI', *p) for p in page)); g.write_at(self.count, struct.pack('<I', len(page))); self._frames()
        im = g.shot().resize(SCREEN, Image.NEAREST); g.write_at(self.count, bytes(4))
        return [im.crop((x, y, x + w, y + h)) for x, y, _, _, w, h, _ in page]

    def _frames(self):
        n = self.g.frames(); assert self.g.wait(lambda: self.g.frames() > n + 2, 5, 0.005), '화면이 멈췄다'

    def sheets(self, regions):
        """표의 큰 그림마다 그림 번호. 네모 하나를 모든 그림에서 그려 보고 내용으로 알아낸다"""
        out = {}
        for r in {r.sheet: r for r in sorted(regions, key=lambda r: -r.size[0] * r.size[1])}.values():      # 큰 그림마다 가장 작은 네모
            for graph, im in zip(self.graphs, self.paint([(n, r.at[0], r.size) for n in self.graphs])):
                if pictures.picture_sum(im) in r.sums:
                    out[r.sheet] = graph
        return out


def off(a, b):
    """다른 점의 수"""
    a, b = a.convert('RGB').tobytes(), b.convert('RGB').tobytes()
    return 0 if a == b else sum(a[i:i + 3] != b[i:i + 3] for i in range(0, len(a), 3))


def every_region(build):
    regions = pictures.load()
    with Game(build, 'pictures', prepare=lambda d: (d / 'diavo_lang' / 'settings.ini').write_text('[loader]\nlanguage=ja\n')) as g:
        g.start().wait_menu(); p = Painter(g); sheets = p.sheets(regions); wanted = {r.sheet for r in regions}
        check(set(sheets) == wanted, f'-{build} 표의 큰 그림 {len(wanted)}장 가운데 {len(sheets)}장을 게임 안에서 찾는다')
        tiles = [(sheets[r.sheet], at, r.size) for r in regions for at in r.at if r.sheet in sheets]; which = [r for r in regions for _ in r.at if r.sheet in sheets]
        japanese = p.paint(tiles); known = [pictures.picture_sum(im) in r.sums for r, im in zip(which, japanese)]
        check(sum(known) >= len(known) - 4, f'-{build} 일본어: 네모 {len(known)}곳 가운데 {sum(known)}곳이 표와 같다 (다른 곳: {sorted({r.id for r, k in zip(which, known) if not k})})')

        def same(lang, label):
            made = {}; shown = p.paint(tiles); wrong = []; touched = 0
            for r, k, a, b in zip(which, known, japanese, shown):
                if k and lang != 'ja' and r.id not in made:
                    made[r.id] = pictures.compose(a, r, lang)
                n = off(b, made[r.id] if k and lang != 'ja' else a); touched += off(a, b) > 0
                if n:
                    wrong.append((r.id, n))
            check(not wrong and (touched == sum(known) if lang != 'ja' else not touched), f'-{build} {label}: 원본과 다른 네모 {touched}곳, 계산한 그림과 어긋난 곳 {wrong[:6]}')

        for lang in pictures.tsv.LANGS:
            g.speak(lang); g.window_size(); same(lang, f'{lang}, 작은 창'); g.window_size(); same(lang, f'{lang}, 큰 창')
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


jobs = [(every_region, b) for b in ('10', '03') if available(b)] + [(on_its_own, (b, lang)) for b in ('10', '03') if available(b) for lang in pictures.tsv.LANGS]
if not jobs:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(lambda j: j[0](j[1]), jobs)
check.done()
