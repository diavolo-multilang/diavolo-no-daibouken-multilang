"""일본어로 고른 화면이 원본과 같은지. 원본은 로더 없이 문자 코드를 932로 고정하고 고정폭 글꼴의 이름을 바로잡아 켠다. 「언어」 줄이 들어간 자리만 뺀다

타이틀 메뉴와 설정 화면은 움직이지 않는 점끼리 비교하고, 도입부의 대사는 글이 다 나온 모습을 차례로 비교한다.
"""
import struct
import sys
import time

from harness import Check, Game, available, japanese_codepage, parallel
import analyze

check = Check()
LINES = 14                           # 비교할 대사의 수
TALK = (12, 252, 330, 292)           # 대사 칸의 글자 자리. 아래쪽의 깜박이는 ▼는 뺀다
OURS = {'타이틀 메뉴': (45, 98, 164, 118), '시스템 설정': (107, 229, 308, 263)}      # 로더가 「언어」 줄을 넣은 자리


def as_in_japan(g):
    """원본이 일본에서 보이는 모습에 맞춘다. 원본은 고정폭 글꼴의 이름을 반각으로 잘못 적어서, 다른 나라 Windows에서는 엉뚱한 글꼴이 나온다"""
    japanese_codepage(g); exe = analyze.Exe(g.dir / 'diavo.exe'); room = g.inj + 0x780
    g.write_at(room, 'ＭＳ ゴシック'.encode('cp932') + b'\0'); wrong = b'\0' + 'MS ゴシック'.encode('cp932') + b'\0'; uses = 0
    for site in exe.relocations():
        at = exe.offset(struct.unpack_from('<I', exe.b, exe.offset(site))[0] - exe.base - 1) if exe.b[exe.offset(site) - 1] == 0x68 else None    # push 글의 주소
        if at and exe.b[at:at + len(wrong)] == wrong:
            g.write_at(g.base + site, struct.pack('<I', room)); uses += 1
    assert uses, '고정폭 글꼴을 만드는 곳을 찾지 못했다'


def dots(im):
    return memoryview(im.convert('RGBX').tobytes()).cast('I')


def still(g, seconds):
    """그동안 움직이지 않은 점의 색. 움직인 점은 None"""
    out, end = dots(g.shot()), time.time() + seconds
    while time.time() < end:
        out = [a if a == b else None for a, b in zip(out, dots(g.shot()))]; time.sleep(0.05)
    return out


def different(a, b, ours=(0, 0, 0, 0)):
    """둘 다 움직이지 않는데 서로 다른 점의 수와, 비교한 점의 비율(%). ours 안은 보지 않는다"""
    left, top, right, bottom = ours; width = 420 * round((len(a) / (420 * 340)) ** 0.5); s = width // 420
    both = [(x, y) for i, (x, y) in enumerate(zip(a, b)) if x is not None and y is not None
            and not (left <= i % width // s < right and top <= i // width // s < bottom)]
    return sum(x != y for x, y in both), len(both) * 100 // len(a)


def talk(g):
    """도입부의 대사 칸을 차례로 찍는다"""
    out, last, since, tapped = [], None, 0, 0
    end = time.time() + 40
    while len(out) < LINES and time.time() < end:
        im = g.shot().crop(TALK).tobytes(); now = time.time()
        if im != last:
            last, since = im, now
        elif now - since > 0.35 and b'\xff\xff\xff' in im and im not in out[-1:]:
            out.append(im); g.tap('Z', hold=0.04, gap=0.02, sure=False); tapped = now
        elif now - max(since, tapped) > 1.2:
            g.tap('Z', hold=0.04, gap=0.02, sure=False); tapped = now
        time.sleep(0.03)
    return out


def tour(job):
    build, kind = job
    def prepare(folder):
        if kind != 'original':
            (folder / 'diavo_lang' / 'settings.ini').write_text(f'[loader]\nlanguage={kind}\n')
    with Game(build, f'ja-{kind}', loader=kind != 'original', prepare=prepare) as g:
        g.start(as_in_japan if kind == 'original' else None).wait_menu()
        out = {'타이틀 메뉴': still(g, 2.5)}
        g.shot(f'japanese-{build}-{kind}-title')
        g.choose(0); time.sleep(0.8); g.tap('Z'); out['대사'] = talk(g)
        g.skip(); g.tap('A', gap=0.4); out['게임 메뉴'] = still(g, 1.2)
        g.tap('RIGHT', 'DOWN', 'Z', gap=0.2); time.sleep(0.3); out['설정'] = still(g, 1.2)
        g.tap('UP', 'UP', 'Z', gap=0.2); time.sleep(0.3); out['시스템 설정'] = still(g, 1.2)
        g.shot(f'japanese-{build}-{kind}-system')
        return out


builds = [b for b in ('10', '03', 'run') if available(b)]
if not builds:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
jobs = [(b, k) for b in builds for k in ('ja', 'original')]
seen = dict(zip(jobs, parallel(tour, jobs)))
for b in builds:
    ours, original = seen[b, 'ja'], seen[b, 'original']
    for name in ('타이틀 메뉴', '게임 메뉴', '설정', '시스템 설정'):
        bad, compared = different(ours[name], original[name], OURS.get(name, (0, 0, 0, 0)))
        check(bad == 0 and compared > 90, f'-{b} {name}: 움직이지 않는 점({compared}%) 가운데 원본과 다른 점 {bad}개')
    a, o = ours['대사'], original['대사']
    check(len(o) == LINES and a == o, f'-{b} 대사: {sum(x == y for x, y in zip(a, o))}/{len(o)}개가 똑같다')
check.done()
