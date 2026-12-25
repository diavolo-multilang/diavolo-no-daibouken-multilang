"""쓸 수 없는 실행 파일이면 문장을 하나도 바꾸지 않고, 이유를 한 번 알려 준 뒤 그대로 켠다. 기록 파일의 내용도 본다"""
import re
import shutil
import sys
import time
from pathlib import Path

from harness import LANG_WINDOW, LANGS, Check, Game, available, japanese_codepage, k32, parallel, white
import analyze

check = Check()
MENU_TEXT = (40, 35, 160, 140)
STRCPY_S = 0x31f49f                # -10


def changed_function(folder):
    """strcpy_s의 첫 명령을 뜻이 같은 다른 바이트로 바꿔, 로더가 찾지 못하게 한다"""
    path = folder / 'diavo.exe'; at = analyze.Exe(path).offset(STRCPY_S); b = bytearray(path.read_bytes())
    assert b[at:at + 2] == b'\x8b\xff'
    b[at] = 0x89; path.write_bytes(b)


def no_translation(folder):
    shutil.rmtree(folder / 'diavo_lang')


def empty_translation(folder):
    for lang in LANGS[1:]:
        (folder / 'diavo_lang' / f'{lang}.txt').write_text(f'# language: {lang}\n# name: {lang}\n', encoding='utf-8')


def shelved_changed(folder):
    old = folder / 'versions' / 'old'; old.mkdir(parents=True)
    for n in ('diavo.exe', 'data.dat', 'winmm.dll'):            # 그 버전의 게임은 옆에 있는 winmm.dll을 올린다. diavo_lang은 위의 것을 쓴다
        shutil.copyfile(folder / n, old / n)
    shutil.copytree(folder / 'data', old / 'data'); changed_function(old)


def shelved(*_):
    """versions의 지원하지 않는 버전은 버전 창에 이미 日本語라고 나와 있어 안내하지 않는다"""
    with Game('10', 'refuse-shelved', prepare=shelved_changed) as g:
        g.start(exe='versions/old/diavo.exe'); g.wait(lambda: g.window('#32770') or g.window(), 40, 0.05)
        if not check(not g.window('#32770'), 'shelved: 안내 없이 켠다'):
            return
        g.wait_menu()
        check(g.changed_code() == [] and 'not supported' in g.log(), 'shelved: 코드는 그대로고 기록에는 남는다')
        g.quit()


def second_of_a_refused(*_):
    """안내창이 떠 있는 동안 하나 더 켜면, 그것도 바로 안내한다. 시작 전의 창을 하나로 묶는 10초를 기다리지 않는다"""
    with Game('10', 'refuse-twice', prepare=changed_function) as g:
        g.start()
        if not check(g.notice(), 'twice: 첫 안내'):
            return
        first, other = g.pi, g.spawn(); g.pi = other; k32.ResumeThread(other.thread); began = time.time()
        shown = g.notice(timeout=7)
        check(shown, f'twice: 하나 더 켠 것도 10초를 기다리지 않고 안내한다 ({time.time() - began:.1f}초)')
        g.pi = first; g._release(other)


def refused(build, slot, prepare, word):
    with Game(build, slot, prepare=prepare) as g:
        g.start(); text = g.notice()
        if not check(text and word in text, f'{slot}: 안내 「{(text or "없음").splitlines()[0] if text else None}」'):
            return
        check(g.dismiss(), f'{slot}: 안내를 닫는다'); g.wait_menu()
        check(not g.window('#32770'), f'{slot}: 안내는 한 번만 뜬다')
        check(g.changed_code() == [], f'{slot}: 코드가 실행 파일 그대로다 {[hex(x) for x in g.changed_code()[:5]]}')
        check('F9' not in g.title() and not g.open_window(), f'{slot}: 언어 창이 없고 제목에도 적지 않는다 ({g.title()!a})')
        check(g.untouched(), f'{slot}: 원본 파일이 그대로다')
        return g.shot(f'refuse-{slot}')


def bad_lines(folder):
    """번역을 고치다 실수한 줄이 섞여도 나머지는 그대로 쓴다. 파일 이름은 만든 사람 마음이다"""
    old, new = folder / 'diavo_lang' / 'ko.txt', folder / 'diavo_lang' / '한국어 고친 것.txt'
    text = old.read_text(encoding='utf-8-sig').rstrip('\n'); old.unlink()
    new.write_text(text + '\n탭이 없는 줄\n冒険に出る\t뷁뷁\n%d回死亡\t%s회 사망\n', encoding='utf-8')
    return text.count('\n') + 1


def logged(build):
    lines = []

    def prepare(folder):
        lines.append(bad_lines(folder)); (folder / 'diavo_lang' / 'settings.ini').write_text('[update]\ncheck=off\n')
    with Game(build, 'log', prepare=prepare, first=True) as g:      # 이름을 바꾼 번역은 정해 둔 것이 없어 첫 언어 창이 뜬다
        g.start(); g.wait(lambda: g.window(LANG_WINDOW), 40); g.press('ENTER'); g.wait_menu(); log = g.log(); n = lines[0]
        for what, pattern in (('로더 버전', r'^Diavolo language loader \d'), ('번역 버전', r'^한국어 고친 것\.txt: ko 2026\.\d+\.\d+, \d{4} lines, 3 bad$'),
                              ('잘못된 줄', rf'^한국어 고친 것\.txt line {n + 1}: no tab$'), ('쓸 수 없는 글자', rf'^한국어 고친 것\.txt line {n + 2}: unknown character$'),
                              ('달라진 서식', rf'^한국어 고친 것\.txt line {n + 3}: %s or %d differs from the japanese$'),
                              ('찾은 수', r'^strings: \d{4} of \d{4} found, \d{4} references, \d+ name slots$'), ('실행 파일', r'^game: built [0-9a-f]{8}, code \d+ bytes'),
                              ('언어', r'^language: 한국어 고친 것 ')):
            check(re.search(pattern, log.replace('\r', ''), re.M), f'-{build} 기록에 {what}이(가) 있다')
        check(':\\' not in log and Path.home().name not in log, f'-{build} 기록에 폴더 경로와 사용자 이름이 없다')
        if build == '10':
            print(log)


def original(*_):
    with Game('10', 'refuse-original', loader=False) as g:
        g.start(patch=japanese_codepage).wait_menu(); return g.shot('refuse-original')


if not (available('10') and available('kr')):
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
shots = parallel(lambda job: job[0](*job[1:]), [
    (original,),
    (refused, 'kr', 'old-korean', None, '원본'),
    (refused, '10', 'changed', changed_function, '지원하지 않는'),
    (refused, '10', 'no-files', no_translation, '번역 파일'),
    (refused, '10', 'empty', empty_translation, '번역 파일'),
    (logged, '10'), *([(logged, '03')] if available('03') else []), (shelved,), (second_of_a_refused,)])
for name, shot in zip(('changed', 'no-files', 'empty'), shots[2:5]):
    check(shot and white(shot, MENU_TEXT) == white(shots[0], MENU_TEXT), f'{name}: 일본어 메뉴가 원본과 같다')
check.done()
