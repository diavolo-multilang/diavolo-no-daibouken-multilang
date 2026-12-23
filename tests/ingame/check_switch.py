"""언어 전환: 메뉴와 이름표가 바뀌는지, 다시 켜도 남는지, 저장할 수 없는 폴더에서도 되는지"""
import os
import re
import stat
import sys
import time

from harness import Check, Game, available, parallel

check = Check()


def names(g):
    """기록에 남은 마지막 전환의 (칸, 글이 있는 칸, 바뀐 칸)"""
    return tuple(map(int, re.findall(r'(\d+) cells, (\d+) filled, (\d+) changed', g.log())[-1]))


def switch(g):
    g.open_window(); g.press('DOWN', 'ENTER'); g.closed()


def difference(a, b):
    a, b = (im.crop((40, 30, 160, 150)).convert('L') for im in (a, b))
    return sum(abs(x - y) > 60 for x, y in zip(a.tobytes(), b.tobytes()))


def names_and_memory(build):
    with Game(build, 'switch') as g:
        g.start().wait_menu()
        korean = g.shot(f'switch-{build}-ko')
        t = time.time(); g.open_window(); g.press('DOWN', 'ENTER'); g.closed()
        ok = g.wait(lambda: difference(korean, g.shot()) > 200, 1, 0.02)
        check(ok, f'-{build} 메뉴 글자가 {time.time() - t:.2f}초 만에 바뀐다')
        japanese = g.shot(f'switch-{build}-ja'); cells, filled, changed = names(g)
        check(filled > 2400 and changed == filled, f'-{build} 이름표 → 일본어: {cells}칸 중 글이 있는 {filled}칸, 바뀐 칸 {changed}')
        switch(g); time.sleep(0.3); cells, filled, changed = names(g)
        check(changed == filled, f'-{build} 이름표 → 한국어: 글이 있는 {filled}칸, 바뀐 칸 {changed}')
        check(difference(korean, g.shot()) < 200 < difference(korean, japanese), f'-{build} 다시 한국어 화면으로 돌아온다')
        switch(g); check(g.quit() == 0, f'-{build} 창을 닫으면 정상으로 끝난다'); g.start().wait_menu()
        check('language: ja' in g.log() and difference(japanese, g.shot()) < 200, f'-{build} 다시 켜면 마지막에 고른 일본어로 시작한다')
        check(g.untouched(), f'-{build} 원본 파일이 그대로다')


def read_only(build):
    def prepare(folder):
        ini = folder / 'diavo_lang' / 'settings.ini'; ini.write_text('[loader]\nlanguage=ko\n'); os.chmod(ini, stat.S_IREAD)
    with Game(build, 'readonly', prepare=prepare) as g:
        g.start().wait_menu(); switch(g)
        check('language: ja' in g.log() and 'settings.ini cannot be written' in g.log(), '설정을 저장할 수 없어도 바뀌고, 기록에 남는다')
        os.chmod(g.dir / 'diavo_lang' / 'settings.ini', stat.S_IWRITE)


jobs = [(names_and_memory, b) for b in ('10', '03') if available(b)] + [(read_only, '10')] * available('10')
if not jobs:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(lambda j: j[0](j[1]), jobs)
check.done()
