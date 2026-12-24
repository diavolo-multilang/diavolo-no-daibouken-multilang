"""게임이 암호화해 둔 문장(사망 원인, 칭호): 목록 전체가 한국어로 나오고, F9로 일본어로 돌아온다"""
import re
import struct
import sys
import time

from harness import Check, Game, available, japanese, parallel

# 겪은 사망 원인의 번호(2바이트씩, 1번부터), 칭호를 얻었는지(1바이트씩), 두 목록에서 보고 있는 쪽
AT = {'10': dict(causes=0xcc51c8, cause_page=0xcb6e1c, factors=0xc3a1f0, factor_page=0xcab540),
      '03': dict(causes=0xcc0ce8, cause_page=0xcb293c, factors=0xc361f0, factor_page=0xca7064)}
check = Check()


def lists(g, at, last_cause, last_factor):
    """자료의 두 목록을 열어 그 쪽까지 넘기며 그린 글: {번호: 사망 원인}, [칭호 화면의 글]"""
    g.write_at(g.base + at['causes'] + 2, struct.pack('<292H', *range(1, 293))); g.write_at(g.base + at['factors'], b'\1' * 51); out = []
    g.tap('A', 'RIGHT', 'DOWN', 'Z', 'DOWN', 'DOWN', 'Z')
    for page, last in ((at['cause_page'], last_cause), (at['factor_page'], last_factor)):
        g.tap('DOWN', 'DOWN', 'Z'); out.append([])                    # 사망 원인 목록은 셋째, Secret Factor는 다섯째 줄이다
        for n in range(1, last + 1):
            g.write_at(g.base + page, struct.pack('<I', n)); time.sleep(0.05); out[-1] += [t[4] for t in g.texts(0.08)]
        g.tap('X')
    g.tap('X', 'X', 'X')
    return dict(m.groups() for t in out[0] if (m := re.fullmatch(r'(\d+):(.*)', t))), out[1]


def look(build):
    with Game(build, 'lists') as g:
        g.start().wait_menu().begin(); time.sleep(1)
        causes, factors = lists(g, AT[build], 30, 9)
        wrong = japanese(f'{n}: {t}' for n, t in causes.items())
        check(len(causes) == 292 and not wrong, f'-{build} 사망 원인 {len(causes)}가지에 일본어가 없다 {wrong[:5] or ""}')
        wrong = japanese(factors)
        check('여기저기 찾아다니는 보스' in factors and not wrong, f'-{build} 칭호 화면에 일본어가 없다 {wrong[:5] or ""}')
        g.open_window(); g.press('UP', 'ENTER'); g.closed(); causes, factors = lists(g, AT[build], 3, 1)
        check(causes.get('26') == 'ﾊｰｳﾞｪｽﾄに細かくきざまれて死亡' and '色々なところに出向くボス' in factors,
              f'-{build} F9로 일본어를 고르면 일본어로 나온다: {causes.get("26")}')


builds = [b for b in AT if available(b)]
if not builds:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(look, builds); check.done()
