"""저장 파일: 한국어로 저장해도 한글 코드가 남지 않는지, 원본·기존 한글판과 서로 통하는지. 로더를 지우면 원래대로인지"""
import shutil
import sys
import time

import savefile
from harness import DIST, Check, Game, available, delete, parallel
import devenv

check = Check()


def different(a, b):
    """화면이 다른 정도(%). 언어에 따라 달라지는 오른쪽 칸은 뺀다"""
    a, b = (im.crop((0, 0, im.width * 340 // 420, im.height)).resize((340, 340)).convert('L').tobytes() for im in (a, b))
    return sum(abs(x - y) > 40 for x, y in zip(a, b)) * 100 / len(a)


def saves(folder):
    return {p.name: p for p in folder.glob('0*.dat')}


def loader_off(g):
    for path in (g.dir / n.name for n in DIST.iterdir()):
        delete(path) if path.is_dir() else path.unlink()


def play(g, what, scene=None):
    """켜서 이어 하고, 같은 곳인지 보고, 창을 닫아 저장한다"""
    g.start().wait_menu(); g.begin(); time.sleep(1.5); now = g.shot()      # 처음에는 던전 이름이 크게 떠 있다
    if scene:
        check(different(scene, now) < 3, f'{what}: 저장한 곳에서 이어진다')
    return now


def korean_and_original(build):
    with Game(build, 'save') as g:
        scene = play(g, '')
        g.tap('A', 'RIGHT', 'DOWN', 'Z', 'UP', 'Z', gap=0.25); time.sleep(0.8); g.tap('Z')
        check(g.ended() == 0, f'-{build} 한국어로 시작해 메뉴의 「종료」로 저장했다: {", ".join(saves(g.dir))}')
        bad = savefile.korean_in(g.dir); check(not bad, f'-{build} 한국어로 저장한 파일에 한글 코드가 없다 {bad or ""}')

        loader_off(g)
        left = {p.name for p in g.dir.iterdir()} - set(saves(g.dir)); check(left == {'diavo.exe', 'data.dat', 'data'}, f'-{build} 로더를 지우면 원본과 저장 파일만 남는다 {left}')
        play(g, f'-{build} 한국어 저장 → 로더 없는 원본', scene)
        check(g.untouched() and not g.changed_code() and 'F9' not in g.title(), f'-{build} 로더를 지우면 원래 상태로 돌아간다')
        check(g.quit() == 0, f'-{build} 원본에서 저장했다')

        shutil.copytree(DIST, g.dir, dirs_exist_ok=True)
        play(g, f'-{build} 원본 저장 → 로더', scene); check('language: ko' in g.log() and g.quit() == 0, f'-{build} 다시 한국어로 이어 하고 정상으로 끝난다')


def old_patch(_):
    with Game('kr', 'save', loader=False) as old:
        scene = play(old, ''); check(old.quit() == 0, '기존 한글판에서 저장했다')
        with Game('10', 'save-kr', saves=saves(old.dir)) as g:
            play(g, '기존 한글판 저장 → 로더', scene); check(g.quit() == 0, '기존 한글판의 저장 파일로 이어 하고 정상으로 끝난다')


def dungeon(_):
    with Game('10', 'save-dungeon', saves=saves(devenv.SAVES)) as g:
        scene = play(g, ''); g.tap('A', 'Z', 'X', 'X', 'S'); time.sleep(0.5); g.shot('save-dungeon')
        check(g.quit() == 0, '기존 한글판의 던전 저장 파일로 이어 하고 정상으로 끝난다')
        bad = savefile.korean_in(g.dir); kept = savefile.names(savefile.unlock((g.dir / '01.dat').read_bytes()))
        check(not bad and '琥珀色' in kept, f'던전에서 한국어로 저장한 파일에 한글 코드가 없다. 저장된 이름 {len(kept)}개는 일본어 그대로다 {bad or ""}')
        loader_off(g); play(g, '던전 저장 → 로더 없는 원본', scene)


jobs = [(korean_and_original, b) for b in ('10', '03', 'run') if available(b)] + [(old_patch, 0)] * (available('kr') and available('10'))
jobs += [(dungeon, 0)] * (available('10') and devenv.SAVES.exists())
if not jobs:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(lambda j: j[0](j[1]), jobs)
check.done()
