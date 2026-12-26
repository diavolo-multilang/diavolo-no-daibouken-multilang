"""오래 돌리기: 아무 키나 누르면서 언어 전환을 되풀이해도 게임이 꺼지지 않는지
    python tests/ingame/soak.py 1 2 3      번호마다 버전 하나에 게임 2개씩을 1분 안쪽으로 돌린다. 여섯 번이면 합계 20분이 넘는다
    python tests/ingame/soak.py run 1 2    적은 버전(10, 03, run)만 돌린다

'new'는 새 게임의 대사, 집, 첫 던전에서, 'dungeon'은 저장해 둔 던전에서 전환한다. F9 창과 게임 안의 「언어」 줄을 모두 쓴다. 끝나면 창을 닫아 저장하고 저장 파일도 본다.
음악은 넷 중 하나만, 번호마다 돌아가며 켠다. 여럿이면 원본도 서로 음악 장치를 기다리느라 멈춘다.
"""
import random
import shutil
import sys
import time

from harness import BOX, Check, Game, available, parallel, u32
import devenv
import savefile

check = Check()
SECONDS = 52
KEEP = devenv.BUILD / 'soak'                   # 던전에서 끝난 저장 파일을 다음 번에 이어 쓴다
KEYS = {'LEFT': 14, 'RIGHT': 14, 'UP': 14, 'DOWN': 14, 'Z': 22, 'X': 8, 'A': 5, 'S': 3, 'C': 3, 'F': 1, 'Q': 1, 'Y': 1, 'SPACE': 1}


class Player:
    def __init__(self, g, seed):
        self.g, self.random, self.keys, self.places, self.restarts = g, random.Random(seed), [], [], 0

    def tap(self, *names):
        for n in names:
            self.keys.append(n); self.g.tap(n, hold=0.03, gap=0.03, sure=False)

    def switch(self, place):
        """F9로 다음 언어를 고른다. 한국어일 때는 글꼴과 효과음 글자도 바꾸고, 가끔은 그대로 한국어로 둔다"""
        self.keys.append('F9')
        for h, cls, _ in self.g.windows():
            if cls in (BOX, 'WHOLE'):          # 게임이 띄운 접속 창 같은 것은 닫는다
                u32.PostMessageW(h, 0x10, 0, 0); time.sleep(0.3)
        if not self.g.open_window():
            raise AssertionError('F9를 눌러도 언어 창이 뜨지 않는다')
        stay = self.random.random() < 0.3
        self.g.press(*(['DOWN', 'DOWN', 'RIGHT', 'DOWN', 'Z'] + (['ESC'] if stay else ['UP', 'UP', 'ENTER']) if self.g.row() == self.g.row('ko') else ['DOWN'] * (3 if self.g.row() == self.g.row('ja') else 1) + ['ENTER']))           # 일본어 아래에는 업데이트 확인과 지금 확인 줄이 있다
        if not self.g.closed(10):              # 원본도 도입부의 어떤 장면에서는 4초쯤 키를 읽지 않는다
            raise AssertionError('언어를 고른 뒤 게임이 다시 움직이지 않는다')
        self.places.append(place)

    def reach(self):
        """타이틀에서 조작할 수 있는 곳까지. 대사 중에도 바꾼다"""
        self.g.start().wait_menu(); self.g.offline(); self.switch('타이틀'); self.g.choose(3); self.switch_by_row('타이틀 메뉴', 3)
        self.g.choose(0); time.sleep(0.5)
        while not self.g.playing():
            self.tap(*['Z'] * 8)
            if len(self.keys) > 12 and not self.g.playing():
                self.switch('대사')
        self.switch('집이나 던전')
        self.tap('A'); time.sleep(0.2); self.switch('메뉴를 연 상태'); self.tap('Z'); time.sleep(0.2); self.switch('메뉴를 연 상태'); self.tap('X', 'X', 'X')
        time.sleep(0.3); self.g.open_settings(7); self.switch_by_row('설정 화면', 3); self.tap('X', 'X', 'X')

    def switch_by_row(self, place, times):
        """커서가 「언어」 줄에 있을 때 결정을 눌러 바꾼다"""
        before = self.g.log().count('language: '); self.g.tap(*['Z'] * times, gap=0.15); self.keys += ['Z'] * times
        if self.g.log().count('language: ') != before + times:
            raise AssertionError(f'{place}의 「언어」 줄로 바뀌지 않는다')
        self.places.append(place)

    def wander(self, end):
        while time.time() < end:
            for _ in range(self.random.randint(4, 14)):
                self.tap(self.random.choices(list(KEYS), KEYS.values())[0])
            self.switch('무작위')


def session(job):
    build, place, seed, music = job; name, began = f'-{build} {place} #{seed}{" 음악" * music}', time.time(); end = began + SECONDS
    kept = KEEP / build; saves = {p.name: p for p in kept.glob('0*.dat')} if place == 'dungeon' else {}
    with Game(build, f'soak-{seed}', saves=saves, music=music) as g:
        p = Player(g, f'{build}-{place}-{seed}'); error = None
        while time.time() < end and not error:
            try:
                p.reach()
                if not saves:                  # 집에서 나가 첫 던전으로
                    p.tap(*['LEFT'] * 6); time.sleep(0.3); p.tap(*'ZZ'); time.sleep(1); p.tap(*'ZZZZZZZZZZZZ')
                p.wander(end)
            except (AssertionError, OSError) as e:
                if g.exit_code() == 0:         # 메뉴의 「종료」를 골랐다
                    p.restarts += 1; saves = {'01.dat'}; g.close()
                else:
                    error = e
        if g.pi and g.alive() and g.window():
            g.shot(f'soak-{seed}-{build}')          # 어디까지 갔는지 눈으로 볼 수 있게
        if not error and g.pi:
            code = g.quit(); error = None if code == 0 else f'창을 닫아도 정상으로 끝나지 않는다 ({code})'
        where = ', '.join(f'{w} {p.places.count(w)}' for w in dict.fromkeys(p.places))
        ok = check(not error, f'{name}: {time.time() - began:.0f}초, 키 {len(p.keys)}번, 전환 {len(p.places)}번 ({where}), 다시 켬 {p.restarts}번')
        if not ok:
            print(f'     {error}\n     마지막 키: {" ".join(p.keys[-80:])}\n     기록: {g.log().splitlines()[-3:]}'); return 0
        bad = savefile.korean_in(g.dir); check(not bad, f'{name}: 저장 파일에 한글 코드가 없다 {bad or ""}')
        if place == 'new' and not kept.exists() and (g.dir / '01.dat').exists():
            kept.mkdir(parents=True)
            for f in g.dir.glob('0*.dat'):
                shutil.copy(f, kept)
        return time.time() - began


BUILDS = ('10', '03', 'run')
seeds = [a for a in sys.argv[1:] if a not in BUILDS] or ['1']
builds = [b for b in BUILDS if available(b) and (b in sys.argv[1:] or not set(BUILDS) & set(sys.argv[1:]))]
if not builds:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
total = 0
for seed in seeds:
    kinds = [(b, k) for b in builds for k in (0, 1)]
    total += sum(parallel(session, [(b, 'dungeon' if (KEEP / b).exists() and k else 'new', f'{seed}{"ab"[k]}', n == int(seed) % len(kinds))
                                    for n, (b, k) in enumerate(kinds)]))
print(f'게임을 돌린 시간 합계 {total / 60:.1f}분'); check.done()
