"""영어와 한국어로 화면을 하나씩 돌며 본다: 글이 상자를 넘지 않는지, 일본어나 전각 숫자가 남지 않았는지, 능력 줄과 하이 스코어의 제목이 제자리에 나오는지"""
import re
import struct
import sys
import time

from harness import ROOT, Check, Game, available, parallel
import screen
import tsv
from check import ODD

DISCS = (101, 107, 116, 120, 200, 205, 300, 306)       # 장비 DISC. 저마다 능력이 하나씩 있다
BOX, SCREEN = 332, 340                                   # 가장 바깥 상자의 오른쪽 선, 화면의 끝. 그 오른쪽은 장비 칸이다
ROWS = {r.ja: r for r in tsv.load(ROOT / 'translations' / 'strings.tsv')}

check = Check()


class Tour:
    """화면을 옮길 때마다 그 화면에만 있는 글이 나왔는지 확인한다. 엉뚱한 화면을 보고 통과하는 일이 없게 한다"""

    def __init__(self, g, lang):
        self.g, self.lang, self.seen = g, lang, {}

    def has(self, mark, drawn):
        """mark는 표의 일본어 문장이거나, 글 하나를 받아 맞는지 답하는 함수다"""
        return any(mark(t) if callable(mark) else getattr(ROWS[mark], self.lang) in t[3] for t in drawn)

    def drawn(self, seconds=0.2, meanwhile=None):
        """그동안 그린 글. 화면에는 늘 글이 있으므로, 없으면 게임이 잠깐 멈춘 것이라 다시 본다"""
        out = [(x, y, font & 0xffff, text) for x, y, _, font, text in self.g.texts(seconds, meanwhile) if text.strip()]
        return out if out or meanwhile or not self.g.alive() else self.drawn(seconds)

    def look(self, name, mark, *keys):
        self.g.tap(*keys, gap=0.3); end = time.time() + 6
        while not self.has(mark, drawn := self.drawn()):
            if time.time() > end:
                self.g.shot(f'screens-{self.g.build}-{self.lang}-lost'); raise AssertionError(f'「{name}」 화면에 가지 못했다: {drawn[:12]}')
        time.sleep(0.3); self.g.shot(f'screens-{self.g.build}-{self.lang}-{name}')
        self.seen[name] = self.seen.get(name, []) + drawn; return drawn

    def until(self, mark, there, seconds):
        """그 글이 보일 때까지, 또는 사라질 때까지 기다린다"""
        end = time.time() + seconds
        while self.has(mark, self.drawn(0.1)) != there:
            if time.time() > end:
                return False
        return True

    def back(self, *marks):
        """안쪽 화면부터 차례로 X로 닫는다. 화면이 밝아지는 동안에는 키가 먹지 않으므로 사라지지 않으면 다시 누른다"""
        for mark in marks:
            for _ in range(4):
                if not self.until(mark, True, 2) or self.g.tap('X', gap=0.2) or self.until(mark, False, 4):
                    break
            else:
                raise AssertionError(f'「{mark}」 화면에서 나오지 못했다')

    def pages(self, name, page, last):
        """목록을 끝까지 넘겨 보고 첫 쪽으로 돌아온다. 제목은 첫 쪽에만 있다"""
        for n in (*range(2, last + 1), 1):
            self.g.write_at(self.g.base + self.g.addr[page], struct.pack('<I', n)); time.sleep(0.05); self.seen[name] += self.drawn(0.1)


def fill(g):
    """확인된 장비 DISC 여덟 장을 갖게 하고 첫 장에는 능력을 모두 붙인다. 사망 원인과 칭호도 모두 얻은 것으로 한다"""
    at = {k: g.base + v for k, v in g.addr.items()}
    g.write_at(at['known'] + 100, b'\1' * 900); g.write_at(at['items'], struct.pack('<I', len(DISCS)))
    for n, item in enumerate(DISCS, 1):
        record = [0] * 30; record[0], record[4], record[5], record[14], record[16] = item, 3, 8, 1, 10
        abilities = DISCS if n == 1 else (item,); record[19] = len(abilities); record[20:20 + len(abilities)] = abilities
        g.write_at(at['bag'] + 60 * n, struct.pack('<30h', *record))
    g.write_at(at['causes'] + 2, struct.pack('<292H', *range(1, 293))); g.write_at(at['factors'], b'\1' * 51)


def tour(job):
    build, lang = job; what = f'-{build} {lang}'; ability = lambda t: t[0] == 60 and 130 < t[1] < 300; active = lambda t: t[0] == 20 and t[1] >= 50 and t[2] == 2
    disc, title = lambda t: 'DISC+3' in t[3], lambda t: t[2] == 14 and t[1] == 5
    with Game(build, f'screens-{lang}', prepare=lambda d: (d / 'diavo_lang' / 'settings.ini').write_text(f'[loader]\nlanguage={lang}\n')) as g:
        g.start().wait_menu(); g.offline(); t = Tour(g, lang)
        t.look('title', '冒険に出る'); t.look('saves', '１： ボス日記を作る', 'Z'); t.back('１： ボス日記を作る')
        t.look('puzzles', '問題作成', 'DOWN', 'DOWN', 'Z'); t.back('問題作成')
        g.choose(0); end = time.time() + 60; t.seen['story'] = []
        while not g.playing() and time.time() < end:
            t.seen['story'] += t.drawn(0.02, lambda: g.tap('Z', hold=0.04, gap=0.06, sure=False))
        time.sleep(0.5); fill(g)
        t.look('menu', '道具   状態', 'A'); t.look('items', disc, 'Z'); t.look('commands', '投げる', 'Z')
        info = t.look('info', ability, 'UP', 'Z'); t.back(ability, '投げる', disc)
        t.look('equipped', lambda t: t[:2] == (20, 32), 'A', 'Z', 'Z', 'Z', 'Z'); time.sleep(1.5)
        t.look('stats', active, 'A', 'RIGHT', 'Z'); t.back(active)

        t.look('setup', 'マップ ON ', 'A', 'RIGHT', 'DOWN', 'Z'); t.look('log', disc, 'DOWN', 'Z'); t.back(disc)
        t.look('records', 'ハイスコア', 'DOWN', 'Z'); t.look('dungeons', 'ホテルの外', 'Z')
        scores = t.look('scores', title, 'Z'); t.back(title, 'ホテルの外')
        t.look('comics', 'ｼﾞｮｼﾞｮの奇妙な冒険\u30001巻', 'DOWN', 'Z'); t.back('ｼﾞｮｼﾞｮの奇妙な冒険\u30001巻')
        t.look('deaths', '\u3000死因リスト', 'DOWN', 'Z'); t.pages('deaths', 'cause_page', 30); t.back('\u3000死因リスト')
        t.look('enemies', '第一部\u3000ﾌｧﾝﾄﾑ･ﾌﾞﾗｯﾄﾞ', 'DOWN', 'Z'); t.back('第一部\u3000ﾌｧﾝﾄﾑ･ﾌﾞﾗｯﾄﾞ')
        t.look('factors', '色々なところに出向くボス', 'DOWN', 'Z'); t.pages('factors', 'factor_page', 9); t.back('色々なところに出向くボス', 'ハイスコア', 'マップ ON ')

        for row, name, mark, leave in ((1, 'colors', '色設定を使用しない', 'X'), (2, 'keys', '攻撃・決定', 'UP Z'), (3, 'gamepad', '攻撃・決定', 'UP Z'), (5, 'map', '透明度を変更', 'X')):
            g.open_settings(row); assert g.read(g.addr['setting'], 1)[0] == row
            if row == 1:
                t.look('system', 'ゲームスピード')
            t.look(name, mark, 'Z'); g.tap(*leave.split(), gap=0.4); check(not t.has(mark, t.drawn()), f'{what}: 「{name}」 화면에서 나왔다'); t.back('マップ ON ')
        check(g.quit() == 0, f'{what}: 화면 {len(t.seen)}개를 돌고 정상으로 끝난다')
        g.start().wait_menu(); g.offline(); saved = t.look('saved', '２： ボス日記を作る', 'Z')
        check(not t.has('１： ボス日記を作る', saved), f'{what}: 저장한 일기가 목록의 첫 줄에 나온다')

    texts = {(name, *one) for name, drawn in t.seen.items() for one in drawn}
    wide = [f'{name}: {text} (x={x}, 끝 {x + screen.width(font, text)})' for name, x, y, font, text in sorted(texts)
            if x < SCREEN and not text.startswith('version') and x + screen.width(font, text) > BOX]
    check(len(texts) > 600 and not wide, f'{what}: 글 {len(texts)}개가 모두 상자 안에 있다 {wide[:5] or ""}')
    causes = {text.split(':')[0] for name, *_, text in texts if name == 'deaths' and re.match(r'\d+:', text)}
    check(len(causes) == 292, f'{what}: 사망 원인 {len(causes)}가지가 모두 나온다')
    lines = [one for one in info if ability(one)]
    check(len(lines) == 8 and {one[2] for one in lines} == {2}, f'{what}: 능력 줄은 설명과 같은 글꼴이다 {lines[:2]}')
    heads = [(x + screen.width(font, text) / 2, text) for x, y, font, text in filter(title, scores)]
    check(len(heads) == 1 and heads[0][1] == getattr(ROWS['ホテルの外'], lang) and abs(heads[0][0] - 173) <= 3, f'{what}: 하이 스코어의 제목이 가운데에 있다 {heads}')
    odd = sorted({(name, text) for name, *_, text in texts if ODD[lang].search(re.sub('[\u3000▼]', '', text))})      # 빈칸과 ▼는 어느 언어에서나 같다
    check(not odd, f'{what}: 다른 언어의 글자나 전각 숫자·부호가 없다 {odd[:8] or ""}')


jobs = [(b, lang) for b in ('10', '03', 'run') if available(b) for lang in ('en', 'ko')]
if not jobs:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(tour, jobs)
check.done()
