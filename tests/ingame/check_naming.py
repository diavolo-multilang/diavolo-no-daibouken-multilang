"""이름 짓기: 입력창에서 친 한글 이름이 물건에 붙고 저장된 뒤에도 남는지, 글자판과 일본어일 때의 원본 동작이 그대로인지"""
import struct
import sys
import time

from harness import LANG_WINDOW, NAME_WINDOW, Check, Game, available, parallel, u32
import codes
import devenv

# 이름 짓는 물건의 번호, 커서, 글자판 종류, 이름 칸(40바이트씩), 이름을 지었는지, 기록. 시험에서만 쓰는 위치
AT = {'10': dict(item=0xc19a4c, cursor=0xcd35ac, charset=0xcac1ee, names=0xcbf3d8, named=0xca88d8, history=0xcb7730),
      '03': dict(item=0xc15a4c, cursor=0xccf0c8, charset=0xca909a, names=0xcbaef8, named=0xca4400, history=None),
      'run': dict(item=0xc1da4c, cursor=0xcd75a4, charset=0xcb1572, names=0xcc33d0, named=0xcac8d8, history=0xcbb728)}
GRID, ORIGINAL_GRID = '직접 입력　삭제　취소　기록　확인', '全角カナ　消す　やめる　履歴　決定'

check = Check()


class Naming(Game):
    def cell(self, rva):
        return codes.decode(self.read(rva, 40).split(b'\0')[0])

    def name(self, item):
        return self.cell(AT[self.build]['names'] + item * 40), self.read(AT[self.build]['named'] + item, 1)[0]

    def opened(self, timeout=3):
        return self.wait(lambda: self.window(NAME_WINDOW), timeout, 0.02) and time.sleep(0.15) is None

    def shut(self):
        """입력창이 닫히고 게임이 다시 움직이는지"""
        gone = self.wait(lambda: not self.window(NAME_WINDOW), 3, 0.02); n = self.frames()
        return gone and self.wait(lambda: self.frames() > n + 2, 3, 0.02)

    def ask(self, item):
        self.call(self.addr['naming'], AT[self.build]['item'], item)

    def point(self, cell):
        """글자판의 커서를 그 칸에 놓는다. 게임도 이 자리에 쓰므로 그대로 남았는지 본다"""
        at = self.base + AT[self.build]['cursor']
        while self.write_at(at, struct.pack('<I', cell)) or time.sleep(0.1) or struct.unpack('<I', self.read_at(at, 4))[0] != cell:
            pass

    def post(self, message, key, info=1):
        u32.PostMessageW(u32.FindWindowExW(self.window(NAME_WINDOW), None, 'EDIT', None), message, key, info)

    def type(self, text):
        for ch in text:
            self.post(0x102, ord(ch))
        time.sleep(0.2)

    def key(self, vk, info=1):
        self.post(0x100, vk, info); time.sleep(0.25)

    def clear(self):
        self.post(0xB1, 0, -1); self.post(0x303, 0, 0); time.sleep(0.1)       # 모두 고르고 지운다


ENTER, ESC, F9 = 0x0d, 0x1b, 0x78


def window(build):
    at = AT[build]
    with Naming(build, 'naming') as g:
        g.start().wait_menu().begin(); time.sleep(0.5)
        g.ask(101); check(g.opened(), f'-{build} 이름을 지으려고 하면 입력창이 뜬다'); g.shot(f'naming-{build}', NAME_WINDOW)
        n = g.frames(); g.type('회복용 A1'); check(g.frames() == n, f'-{build} 창이 떠 있는 동안 게임은 멈춘다')
        g.key(ENTER, 0x40000001); check(g.window(NAME_WINDOW), f'-{build} 누르고 있던 Enter로는 정해지지 않는다')
        g.key(ENTER); check(g.shut() and g.name(101) == ('회복용 A1', 1), f'-{build} Enter로 정한 이름이 물건에 붙는다: {g.name(101)}')
        if at['history']:
            check(g.cell(at['history']) == '회복용 A1', f'-{build} 이름 기록의 맨 앞에 들어간다: {g.cell(at["history"])}')

        g.ask(102); g.opened(); g.type('회뷁'); g.key(ENTER); check(g.window(NAME_WINDOW), f'-{build} 쓸 수 없는 글자가 있으면 닫히지 않는다'); g.shot(f'naming-{build}-bad', NAME_WINDOW)
        g.clear(); g.type('가나다라마바사아자차카'); g.key(ENTER); check(g.window(NAME_WINDOW), f'-{build} 너무 길면 닫히지 않는다'); g.shot(f'naming-{build}-long', NAME_WINDOW)
        g.key(F9); check(g.window(NAME_WINDOW) and not g.window(LANG_WINDOW), f'-{build} 입력창에서는 F9가 아무 일도 하지 않는다')
        g.key(ESC); drawn = {t[4] for t in g.texts(0.3)} if g.shut() else set()
        check(GRID in drawn and g.name(102) == ('', 0), f'-{build} Esc를 누르면 원래 글자판이 나온다'); g.shot(f'naming-{build}-grid')
        g.point(0); g.tap('Z'); check(g.opened(), f'-{build} 글자판의 「직접 입력」을 고르면 창이 다시 뜬다')
        check(g.read(at['charset'], 1) == b'\0', f'-{build} 글자판의 종류는 바뀌지 않는다')
        g.key(ENTER); check(g.shut() and g.name(102) == ('', 0), f'-{build} 빈칸으로 정하면 아무것도 바꾸지 않고 닫힌다'); drawn = {t[4] for t in g.texts(0.3)}
        check(GRID not in drawn, f'-{build} 글자판도 닫혔다')

        g.ask(103); g.opened(); u32.PostMessageW(g.window(NAME_WINDOW), 0x10, 0, 0); check(g.shut(), f'-{build} 창을 닫아도 게임은 이어진다')
        g.tap('DOWN', 'Z'); g.point(4); g.tap('Z'); g.wait(lambda: g.name(103)[1], 2)
        check(g.name(103)[1] == 1 and len(g.name(103)[0]) == 1, f'-{build} 글자판으로도 지을 수 있다: {g.name(103)}')

        g.ask(104); g.opened(); g.key(ESC); g.shut(); g.speak('ja'); drawn = {t[4] for t in g.texts(0.3)}
        check(ORIGINAL_GRID in drawn and not g.window(NAME_WINDOW), f'-{build} 글자판에서 일본어로 바꾸면 원래 글자판이다')
        g.point(0); g.tap('Z'); check(not g.window(NAME_WINDOW) and g.read(at['charset'], 1) == b'\1', f'-{build} 일본어일 때 첫 칸은 원래대로 글자판을 바꾼다')
        g.tap('X'); g.ask(105); check(not g.opened(1.0), f'-{build} 일본어일 때는 입력창이 뜨지 않는다'); g.tap('X')
        g.speak('en'); g.ask(107); opened, title = g.opened(), g.title(NAME_WINDOW); g.shot(f'naming-{build}-en', NAME_WINDOW); g.type('Healing A1 (3 left)!'); g.key(ENTER)
        check(opened and title == 'Name' and g.shut() and g.name(107) == ('Healing A1 (3 left)!', 1), f'-{build} 영어일 때도 입력창에서 스무 자까지 지을 수 있다: {g.name(107)}')
        g.ask(108); g.opened(); g.key(ESC); g.shut(); drawn = {t[4] for t in g.texts(0.3)}; g.shot(f'naming-{build}-en-grid'); g.tap('X')
        check('Type it   Del   Quit    Log   OK' in drawn, f'-{build} 영어일 때의 글자판')
        g.speak('ko'); g.ask(106); g.opened(); g.type('끄기')
        check(g.quit() == 0, f'-{build} 입력창이 떠 있을 때 게임을 끝내도 멈추지 않는다')


def bag(g):
    texts = [t for t in g.texts(0.3, lambda: g.tap('A', 'Z', gap=0.35)) if t[4].strip()]
    return [t[4] for t in texts if t[0] == 40 and 45 <= t[1] <= 243]


def saved(_):
    """던전에서 실제 메뉴로 이름을 짓고, 저장하고, 다시 켜서 본다"""
    name = '회복약 (3개)'
    with Naming('10', 'naming-save', saves={p.name: p for p in devenv.SAVES.glob('0*.dat')}) as g:
        g.start().wait_menu().begin(); time.sleep(1); items = bag(g); row = next(i for i, t in enumerate(items) if t.startswith('보라색'))
        g.tap(*['DOWN'] * row, gap=0.12); g.tap('Z', 'DOWN', 'DOWN', 'DOWN', 'Z', gap=0.15)
        check(g.opened(), '물건의 메뉴에서 「이름」을 고르면 입력창이 뜬다'); g.type(name); g.key(ENTER); g.shut(); time.sleep(0.5); g.tap('X', 'X', 'X')
        same = items.count(items[row]); now = bag(g); check(now.count(name) == same, f'같은 종류의 물건 {same}개가 모두 그 이름으로 보인다: {now}'); g.tap('X', 'X')
        check(g.quit() == 0, '저장하고 끝냈다')
        g.start().wait_menu().begin(); time.sleep(1); now = bag(g); check(now.count(name) == same, f'다시 켜도 이름이 남아 있다: {now}'); g.tap('X', 'X')
        g.speak('ja'); now = bag(g); g.shot('naming-japanese'); g.tap('X', 'X')
        check(now.count(name) == same and 'ﾊｰﾐｯﾄﾊﾟｰﾌﾟﾙのDISC' in now, f'일본어로 바꿔도 지은 이름은 한글로 보인다: {now}')
        check(g.quit() == 0, '일본어로 저장하고 정상으로 끝난다')


jobs = [(window, b) for b in ('10', '03', 'run') if available(b)] + [(saved, 0)] * (available('10') and devenv.SAVES.exists())
if not jobs:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(lambda j: j[0](j[1]), [j for j in jobs if len(sys.argv) < 2 or j[0].__name__ == sys.argv[1]])
check.done()
