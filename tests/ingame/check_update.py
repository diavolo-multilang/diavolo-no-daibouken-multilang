"""게임 안의 업데이트: 타이틀에서 묻는 창, 받아 바꾸고 다시 켜기, 나중에, 끄기, 조용해야 할 때, 던전·집, 창마다의 모양.
타이틀이 아닌 화면, 최소화, 언어를 바꾼 때, versions의 게임, 끝내지 못한 업데이트도 본다.
서버는 127.0.0.1의 시험 서버뿐이다(server.py). 인자로 시험 이름(함수 이름)을 주면 그것만 한다.
"""
import ctypes as C
import ctypes.wintypes as W
import datetime
import hashlib
import os
import re
import shutil
import sys
import tempfile
import time
import traceback
from pathlib import Path

import server
from harness import DIALOG_WINDOW, LANG_WINDOW, MENU, ROOT, SOURCES, VK, Check, Game, available, devenv, k32, parallel, sha256, u32

check = Check()
if not available('10'):
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
WORK = tempfile.TemporaryDirectory()
SAVES = {p.name: p for p in devenv.SAVES.glob('0*.dat')} if devenv.SAVES.exists() else {}
TEXT = {lang: dict(re.findall(r'(?m)^# (\w+): (.*?)\s*$', (ROOT / 'translations' / f'{lang}.header.txt').read_text(encoding='utf-8'))) for lang in ('ko', 'en')}
ANSWER = '/releases/latest/download/update.txt'
k32.CreateFileW.restype = W.HANDLE


def serve(tag):
    return server.Server(Path(WORK.name) / tag)


def package_path(s):
    return f'/releases/download/{s.version}/{s.name}'


def settings(g):
    return (g.dir / 'diavo_lang' / 'settings.ini').read_text(encoding='utf-8', errors='replace')


def day(g):
    found = re.search(r'(?m)^day[ \t]*=[ \t]*(\d+)', settings(g))
    return found and found[1]


def snapshot(g):
    """업데이트가 건드리면 안 되는 것: 저장 파일, 설정, 남의 파일"""
    files = [*g.dir.glob('0*.dat'), g.dir / 'diavo_lang' / 'settings.ini', g.dir / 'memo.txt']
    return {p.name: p.read_bytes() for p in files if p.exists()}


def tree(g):
    """로더와 번역. 아무것도 바뀌지 않았는지 볼 때"""
    files = [g.dir / 'winmm.dll', *(g.dir / 'diavo_lang').rglob('*')]
    return {str(p.relative_to(g.dir)): sha256(p) for p in files if p.is_file() and p.name not in ('log.txt', 'settings.ini')}


def shown(g):
    return g.title(DIALOG_WINDOW) if g.window(DIALOG_WINDOW) else None


def dialog(g, title, timeout=30):
    """그 제목의 창이 뜬다"""
    ok = g.wait(lambda: shown(g) == title, timeout, 0.02)
    if ok:
        time.sleep(0.3)
    else:
        print(f'     떠 있는 창: {shown(g)!r}')
    return ok


def key(g, *names):
    for n in names:
        g.post_key(VK[n], DIALOG_WINDOW); time.sleep(0.15)


def moving(g):
    n = g.frames(); return g.wait(lambda: g.frames() > n + 1, 5, 0.02)


def closed(g):
    """창이 닫히고 게임이 다시 움직인다"""
    return g.wait(lambda: not g.window(DIALOG_WINDOW), 5, 0.02) and moving(g)


def quiet(g, seconds=3):
    """그동안 아무 창도 뜨지 않는다"""
    return not g.wait(lambda: g.window(DIALOG_WINDOW), seconds, 0.05)


def rows_move(g):
    """창의 줄이 둘 이상이면 아래 키에 모양이 바뀐다"""
    before = g.shot(cls=DIALOG_WINDOW).tobytes(); key(g, 'DOWN'); after = g.shot(cls=DIALOG_WINDOW).tobytes()
    if after != before:
        key(g, 'UP')
    return after != before


def ask(g):
    """F9 창의 맨 아랫줄 「지금 확인」. 위로 넘어가면 맨 아랫줄이다"""
    assert g.open_window(), 'F9 창이 뜨지 않는다'
    g.press(*['UP'] * (g.row() + 1), 'ENTER')


def answer(s):
    """붙들고 있던 update.txt를 다 보내고, 로더가 받을 틈을 둔다"""
    s.go.set(); ok = s.served.wait(10); time.sleep(1); return ok


def on_screen(w):
    r = W.RECT(); u32.GetWindowRect(w, C.byref(r))
    return r.left >= 0 and r.top >= 0 and r.right <= u32.GetSystemMetrics(0) and r.bottom <= u32.GetSystemMetrics(1)


def minimise(g, game):
    u32.ShowWindow(game, 6); return g.wait(lambda: u32.IsIconic(game), 5, 0.02)


def restore(g, game):
    u32.ShowWindow(game, 9); return g.wait(lambda: not u32.IsIconic(game), 5, 0.02)


def toggle_checks(g):
    """F9 창의 아래에서 둘째 줄 「업데이트 확인」"""
    assert g.open_window(), 'F9 창이 뜨지 않는다'
    g.press(*['UP'] * (g.row() + 2), 'ENTER', 'ESC'); g.closed()


def first_row(g):
    return {(x, y): text for x, y, _, _, text in g.texts(0.3)}.get((45, 40))


def logged(g, line, timeout=20):
    return g.wait(lambda: line in g.log(), timeout, 0.05)


def flow(build, lang):
    """타이틀에서 묻고, 받아 바꾸고, 스스로 다시 켜져 새 판이 된다"""
    text, tag = TEXT[lang], f'-{build} {lang}:'

    def prepare(d):
        s.point(d, lang); (d / 'memo.txt').write_bytes(b'mine\r\n')
        if not SAVES or build != '10':
            (d / '09.dat').write_bytes(b'a save')
        edited = d / 'diavo_lang' / 'ko.txt'; edited.chmod(0o666); edited.write_bytes(edited.read_bytes() + '# 내가 고친 줄\r\n'.encode())
    with serve(f'flow-{build}-{lang}') as s, Game(build, f'update-flow-{lang}', saves=SAVES if build == '10' else None, prepare=prepare) as g:
        g.start().wait_menu()
        check(dialog(g, text['update_found']), f'{tag} 켜면 타이틀에서 새 번역이 나왔다고 묻는다')
        check(g.state() == MENU, f'{tag} 묻는 것은 타이틀 메뉴에서다')
        g.shot(f'update-found-{build}-{lang}', DIALOG_WINDOW)
        n = g.frames(); time.sleep(0.5); check(g.frames() == n, f'{tag} 창이 떠 있는 동안 게임이 멈춘다')
        check(s.requests == [ANSWER], f'{tag} 켤 때 update.txt만 한 번 받았다: {s.requests}')
        before = snapshot(g); edited = (g.dir / 'diavo_lang' / 'ko.txt').read_bytes()
        key(g, 'ENTER')
        check(dialog(g, text['update_done'], 60), f'{tag} 「지금 업데이트」를 고르면 받아 바꾸고 알린다')
        g.shot(f'update-done-{build}-{lang}', DIALOG_WINDOW)
        check(snapshot(g) == before, f'{tag} 받아 바꾸는 것은 저장 파일, 설정, 남의 파일을 바이트까지 건드리지 않는다')
        check('update: installed, 1 edited file(s) kept' in g.log(), f'{tag} 고친 파일 하나를 남겼다고 적는다')
        check(rows_move(g), f'{tag} 타이틀에서는 「다시 켜기」와 「나중에」가 있다')
        key(g, 'ENTER')
        g.follow().wait_menu()
        check(quiet(g), f'{tag} 「게임 다시 켜기」로 다시 켜지고, 같은 날에는 묻지 않는다')
        check(s.requests == [ANSWER, package_path(s)], f'{tag} 다시 접속하지 않는다: {s.requests}')
        if lang == 'ko':
            check(first_row(g) == server.TITLE, f'{tag} 타이틀 첫 줄이 새 번역이다: {first_row(g)}')
        check(not (g.dir / 'diavo_lang' / 'update').exists(), f'{tag} 두 번째로 켜면 받아 둔 것을 치운다')
        after = snapshot(g)
        changed = [k for k in before | after if before.get(k) != after.get(k) and k != '00.dat']      # 00.dat는 게임이 끝날 때마다 다시 쓴다
        check(not changed, f'{tag} 다시 켠 뒤에도 저장 파일과 설정과 남의 파일은 그대로다: {changed}')
        check(any(p.read_bytes() == edited for p in (g.dir / 'diavo_lang' / 'mine').rglob('*') if p.is_file()), f'{tag} 고친 ko.txt는 diavo_lang/mine에 남는다')
        same = [n for n in ('winmm.dll', 'diavo_lang/ko.txt', 'diavo_lang/version.txt') if (g.dir / n).read_bytes() != s.files[n]]
        check(not same, f'{tag} 로더와 번역이 새 판의 것이다: {same}')
        g.open_window(); g.shot(f'update-after-f9-{build}-{lang}', LANG_WINDOW); g.press('ESC')
        check(g.closed() and g.quit() == 0, f'{tag} 정상으로 끝난다')


def later():
    with serve('later') as s, Game('10', 'update-later', prepare=lambda d: s.point(d)) as g:
        g.start().wait_menu()
        check(dialog(g, TEXT['ko']['update_found']), '나중에: 묻는다')
        before = tree(g); key(g, 'DOWN', 'ENTER')
        check(closed(g) and quiet(g), '「나중에」를 고르면 게임으로 돌아가고, 타이틀에 있어도 다시 묻지 않는다')
        check(day(g) == f'{datetime.date.today():%Y%m%d}' and g.quit() == 0, f'물은 날을 적는다: {day(g)}')
        g.start().wait_menu()
        check(quiet(g) and s.requests == [ANSWER], f'같은 날 다시 켜면 묻지도 접속하지도 않는다: {s.requests}')
        g.quit()
        ini = g.dir / 'diavo_lang' / 'settings.ini'
        ini.write_bytes(re.sub(rb'(?m)^day[ \t]*=[ \t]*\d+', f'day={datetime.date.today() - datetime.timedelta(1):%Y%m%d}'.encode(), ini.read_bytes()))
        g.start().wait_menu()
        check(dialog(g, TEXT['ko']['update_found']) and s.requests == [ANSWER] * 2, '다음 날에는 다시 묻는다')
        key(g, 'ESC')
        check(closed(g) and tree(g) == before and g.quit() == 0, 'Esc로 닫으면 아무것도 바뀌지 않는다')


def off():
    with serve('off') as s, Game('10', 'update-off', prepare=lambda d: s.point(d, check=False)) as g:
        g.start().wait_menu()
        check(quiet(g) and s.requests == [], f'업데이트 확인을 끄면 접속하지 않는다: {s.requests}')
        ask(g)
        check(dialog(g, TEXT['ko']['update_found']) and s.requests == [ANSWER], '꺼 두어도 「지금 확인」은 확인하고 묻는다')
        key(g, 'ESC')
        check(closed(g) and g.quit() == 0, '닫으면 게임으로 돌아간다')


def silent():
    """저절로 하는 확인은 잘못도 최신도 말없이 지나간다"""
    for mode, line in (('latest', 'update: up to date'), ('sign', 'update: the answer or the file is not valid'),
                       ('drop', 'update: no connection'), ('404', 'update: no connection'), ('nowhere', 'update: no connection')):
        with serve(f'silent-{mode}') as s, Game('10', f'update-{mode}', prepare=lambda d: s.point(d, alive=mode != 'nowhere')) as g:
            s.mode = mode
            g.start().wait_menu(); before = tree(g)
            check(logged(g, line) and quiet(g), f'저절로 한 확인, {mode}: 창 없이 기록만 남긴다')
            check((day(g) is not None) == (mode == 'latest'), f'{mode}: 「최신」이었을 때만 오늘 확인했다고 적는다: {day(g)}')
            check(tree(g) == before and g.quit() == 0, f'{mode}: 아무것도 바뀌지 않는다')


def join():
    """저절로 하는 확인이 끝나기 전에 「지금 확인」, 그리고 끝내기"""
    with serve('join') as s, Game('10', 'update-join', prepare=lambda d: s.point(d)) as g:
        s.mode = 'hold'
        g.start().wait_menu()
        check(quiet(g, 1), '대답이 오기 전에는 아무것도 뜨지 않고 게임은 돈다')
        ask(g)
        check(dialog(g, TEXT['ko']['update_asking']), '「지금 확인」은 저절로 하는 것을 기다린다')
        key(g, 'ENTER')
        check(closed(g), '기다리기를 취소할 수 있다')
        ask(g); dialog(g, TEXT['ko']['update_asking']); s.go.set()
        check(dialog(g, TEXT['ko']['update_found']) and s.requests == [ANSWER], f'두 번 받지 않고 그 대답으로 묻는다: {s.requests}')
        key(g, 'ESC')
        check(closed(g) and quiet(g) and g.quit() == 0, '한 번 물은 것은 저절로 다시 묻지 않는다')
    with serve('join-end') as s, Game('10', 'update-end', prepare=lambda d: s.point(d)) as g:
        s.mode = 'hold'
        g.start().wait_menu()
        check(g.wait(lambda: s.requests, 10) and g.quit(10) == 0, '받는 중에 끝내도 게임이 기다리지 않는다')


def away(lang):
    """던전이나 집: 저절로 묻지 않고, 「지금 확인」으로 바꾼 뒤에도 게임을 닫지 않는다"""
    text, other = TEXT[lang], 'en' if lang == 'ko' else 'ko'
    with serve(f'away-{lang}') as s, Game('10', f'update-away-{lang}', saves=SAVES, prepare=lambda d: s.point(d, lang)) as g:
        s.mode = 'hold'
        g.start().wait_menu().begin()
        check(answer(s), f'{lang}: 조작하는 동안 대답이 왔다')
        check(quiet(g, 4) and moving(g), f'{lang}: 던전·집에서는 저절로 묻지 않는다')
        s.mode = 'ok'; ask(g)
        check(dialog(g, text['update_found']), f'{lang}: 「지금 확인」으로는 거기서도 묻는다')
        key(g, 'ENTER')
        check(dialog(g, text['update_done'], 60), f'{lang}: 받아 바꾼다')
        g.shot(f'update-done-away-{lang}', DIALOG_WINDOW)
        check(not rows_move(g), f'{lang}: 타이틀이 아니면 「확인」 한 줄뿐이고 다시 켜기가 없다')
        key(g, 'ENTER')
        check(closed(g), f'{lang}: 게임을 닫지 않고 돌아간다')
        requests = list(s.requests)
        g.speak(other); ask(g)
        check(dialog(g, TEXT[other]['update_done']) and s.requests == requests, f'{other}: 바꾼 뒤의 「지금 확인」은 접속하지 않고 다시 알린다')
        g.shot(f'update-done-away-{other}', DIALOG_WINDOW)
        key(g, 'ENTER')
        check(closed(g) and g.quit() == 0, f'{lang}: 정상으로 끝난다')


def minimised():
    """최소화해 둔 동안에는 묻지 않고, 창은 화면 안에 뜬다"""
    text = TEXT['ko']
    with serve('minimised') as s, Game('10', 'update-min', prepare=lambda d: s.point(d)) as g:
        s.mode = 'hold'
        g.start().wait_menu(); game = g.window()
        check(minimise(g, game) and answer(s), '최소화해 둔 채로 대답이 왔다')
        check(quiet(g, 3), '최소화해 두면 묻지 않는다')
        restore(g, game)
        check(dialog(g, text['update_found']) and on_screen(g.window(DIALOG_WINDOW)), '다시 키우면 화면 안에서 묻는다')
        key(g, 'DOWN', 'ENTER')
        check(closed(g) and u32.IsWindowEnabled(game), '「나중에」 뒤에 게임을 그대로 쓴다')
        minimise(g, game)
        u32.PostMessageW(game, 0x100, VK['F9'], 1); u32.PostMessageW(game, 0x101, VK['F9'], 0xC0000001 - (1 << 32))      # 최소화한 창에는 누른 것처럼 넣는 수밖에 없다
        check(g.wait(lambda: g.window(LANG_WINDOW), 5, 0.02) and on_screen(g.window(LANG_WINDOW)), '최소화한 채의 F9 창도 화면 안에 뜬다')
        g.press('ESC'); g.wait(lambda: not g.window(LANG_WINDOW), 5, 0.02); restore(g, game)
        ask(g); dialog(g, text['update_found']); window = g.window(DIALOG_WINDOW)
        minimise(g, game); time.sleep(0.5); restore(g, game); time.sleep(0.5)
        check(u32.IsWindowVisible(window) and on_screen(window), '창을 띄운 채 최소화했다가 되살려도 창이 보인다')
        key(g, 'ESC')
        check(closed(g) and u32.IsWindowEnabled(game) and g.quit() == 0, '닫으면 게임을 그대로 쓴다')


def screens(build):
    """타이틀 메뉴가 뒤에 그려져 있어도 세이브 고르기, 지우기, 불러오는 동안은 타이틀이 아니다"""
    text, tag = TEXT['ko'], f'-{build}:'
    with serve(f'screens-{build}') as s, Game(build, 'update-screens', saves=SAVES, prepare=lambda d: s.point(d)) as g:
        s.mode = 'hold'

        def title():
            s.go.clear(); s.served.clear(); s.point(g.dir)
            g.start()
            if build == '03' and dialog(g, text['saves_done'], 10):          # -10 세이브를 이 버전 것으로 바꿨다는 창. 처음 켤 때만 뜬다
                key(g, 'ENTER')
            g.wait_menu()
        for row, name in ((0, '세이브 고르기'), (1, '일기 지우기')):
            title()
            if row == 0:
                line = re.findall(r'title screen number at ([0-9A-Fa-f]+)', g.log())
                check(line and int(line[-1], 16) == g.base + g.addr['state'], f'{tag} 로더가 찾은 화면 번호의 자리가 맞다: {line}')
            g.choose(row); time.sleep(1.0)
            check(g.state() != MENU and answer(s), f'{tag} {name}에 있는 동안 대답이 왔다 (상태 {g.state()})')
            check(quiet(g, 2), f'{tag} {name}에서는 묻지 않는다')
            g.tap('X', gap=0.5)
            check(dialog(g, text['update_found']), f'{tag} 타이틀로 돌아오면 묻는다')
            key(g, 'ESC'); closed(g); g.quit()
        title()
        g.choose(0); time.sleep(1.0); g.tap('Z'); answer(s)
        g.skip()
        check(quiet(g, 2), f'{tag} 세이브를 불러오는 동안 온 대답으로 묻지 않는다')
        s.mode = 'ok'; ask(g)
        check(dialog(g, text['update_found']), f'{tag} 거기서는 「지금 확인」으로만 묻는다')
        key(g, 'ENTER')
        check(dialog(g, text['update_done'], 60) and not rows_move(g), f'{tag} 받아 바꾼 뒤에도 다시 켜기가 없다')
        key(g, 'ENTER')
        check(closed(g) and g.quit() == 0, f'{tag} 정상으로 끝난다')


def language():
    """대답이 온 뒤에 언어를 바꿔도 소식까지 그 언어로 보인다"""
    with serve('language-en') as s, Game('10', 'update-en', prepare=lambda d: s.point(d, 'en')) as g:
        g.start().wait_menu()
        check(dialog(g, TEXT['en']['update_found']), '영어로 켠 게임이 묻는다')
        want = g.shot(cls=DIALOG_WINDOW).tobytes(); key(g, 'ESC'); closed(g); g.quit()
    with serve('language') as s, Game('10', 'update-switch', prepare=lambda d: s.point(d)) as g:
        g.start()
        check(s.served.wait(20) and g.wait(lambda: g.window() and g.frames() > 2, 20), '대답이 왔다')
        time.sleep(0.5)
        check(g.state() < MENU and g.speak('en'), f'타이틀 전에 영어로 바꾼다 (상태 {g.state()})')
        g.wait_menu()
        check(dialog(g, TEXT['en']['update_found']), '타이틀에서 묻는다')
        g.shot('update-found-switched-en', DIALOG_WINDOW)
        check(g.shot(cls=DIALOG_WINDOW).tobytes() == want, '소식까지 영어로 켠 게임의 창과 똑같다')
        key(g, 'ESC')
        check(closed(g) and g.quit() == 0, '정상으로 끝난다')


def shelved():
    """versions의 게임에서 업데이트하면 주 폴더와 그 폴더의 로더가 새것이 되고, 옛 로더는 남지 않는다"""
    text = TEXT['ko']
    sub = Path('versions') / '0.16-03 시험'

    def prepare(d):
        s.point(d); (d / sub).mkdir(parents=True)
        for n in ('diavo.exe', 'data.dat'):
            shutil.copyfile(SOURCES['03'] / n, d / sub / n)
        shutil.copytree(SOURCES['03'] / 'data', d / sub / 'data')
    with serve('shelved') as s, Game('10', 'update-shelved', prepare=prepare) as g:
        exe = str(sub / 'diavo.exe')
        g.start()
        check(dialog(g, text['shelf_title']), '버전 창이 뜬다')
        key(g, 'DOWN', 'ENTER')
        g.follow(exe=exe, build='03').wait_menu()
        check(dialog(g, text['update_found']), 'versions의 게임이 묻는다')
        key(g, 'ENTER')
        check(dialog(g, text['update_done'], 60), '받아 바꾼다')
        key(g, 'ENTER')
        g.follow(exe=exe, build='03').wait_menu()
        check(first_row(g) == server.TITLE and quiet(g), '다시 켜면 새 번역이다')
        same = [str(d) for d in (g.dir, g.dir / sub) if (d / 'winmm.dll').read_bytes() != s.files['winmm.dll']]
        check(not same, f'두 폴더의 로더가 새것이다: {same}')
        check(not (g.dir / sub / 'winmm.old').exists(), '다시 켠 뒤에는 옛 로더가 남지 않는다')
        check(g.quit() == 0, '정상으로 끝난다')


def switched_off():
    """저절로 하는 확인이 끝나기 전에 꺼 버리면 묻지 않는다"""
    with serve('switched-off') as s, Game('10', 'update-switched', prepare=lambda d: s.point(d)) as g:
        s.mode = 'hold'
        g.start().wait_menu()
        toggle_checks(g)
        check(answer(s) and quiet(g, 3), '확인을 꺼 두면 먼저 시작한 확인의 대답으로도 묻지 않는다')
        toggle_checks(g)
        check(dialog(g, TEXT['ko']['update_found']), '다시 켜면 받아 둔 대답으로 묻는다')
        key(g, 'ESC')
        check(closed(g) and g.quit() == 0, '정상으로 끝난다')


def half_done():
    """끊긴 업데이트는 번역을 읽기 전에 되돌린다"""
    def prepare(d):
        lang = d / 'diavo_lang'; run = lang / 'update' / '1'
        for part in ('old', 'new'):
            (run / part / 'diavo_lang').mkdir(parents=True)
        original = (lang / 'ko.txt').read_bytes()
        (run / 'old' / 'diavo_lang' / 'ko.txt').write_bytes(original); (d / 'ko.original').write_bytes(original)
        (lang / 'ko.txt').chmod(0o666); (lang / 'ko.txt').write_bytes(original.replace('모험 떠나기'.encode(), server.TITLE.encode()))
        (run / 'new' / 'diavo_lang' / 'version.txt').write_bytes(b'version: 2099.1.1\n')       # 마지막에 놓을 것이 남았다: 끝내지 못했다
        (run / 'added').write_bytes(hashlib.sha256((lang / 'version.txt').read_bytes()).hexdigest().encode() + b'\n')
    with Game('10', 'update-half', prepare=prepare) as g:
        g.start().wait_menu()
        check(first_row(g) == '모험 떠나기', f'반만 바뀐 번역은 읽히지 않는다: {first_row(g)}')
        same = (g.dir / 'diavo_lang' / 'ko.txt').read_bytes() == (g.dir / 'ko.original').read_bytes()
        check(same and not (g.dir / 'diavo_lang' / 'update').exists(), '옛 것으로 되돌리고 치운다')
        check(g.quit() == 0, '정상으로 끝난다')


def tour(build, lang):
    """「지금 확인」이 띄우는 창을 하나씩 찍는다"""
    text, tag = TEXT[lang], f'-{build} {lang}:'
    with serve(f'tour-{build}-{lang}') as s, Game(build, f'update-tour-{lang}', prepare=lambda d: s.point(d, lang, check=False)) as g:
        g.start().wait_menu()
        before = tree(g)
        g.open_window(); g.shot(f'update-f9-{build}-{lang}', LANG_WINDOW); g.press('ESC'); g.closed()

        def window(mode, title, name, timeout=30):
            s.mode = mode; ask(g)
            check(dialog(g, text[title], timeout), f'{tag} {name}: {text[title]}')
            g.shot(f'update-{name}-{build}-{lang}', DIALOG_WINDOW)
        window('hold', 'update_asking', 'asking')
        key(g, 'ENTER'); s.go.set()
        check(closed(g) and quiet(g, 1), f'{tag} 「확인하는 중」에 취소하면 다른 창 없이 돌아간다')
        window('latest', 'update_latest', 'latest'); key(g, 'ENTER'); check(closed(g), f'{tag} 확인을 누르면 닫힌다')
        window('format', 'update_by_hand', 'byhand'); key(g, 'DOWN', 'ENTER')
        check(closed(g) and 'a test does not open the page' in g.log(), f'{tag} 직접 받는 창의 둘째 줄은 배포 페이지다')
        window('sign', 'update_bad', 'bad')
        check(not rows_move(g), f'{tag} 올바르지 않을 때는 페이지로 보내지 않는다'); key(g, 'ENTER'); check(closed(g), f'{tag} 닫힌다')
        window('drop', 'update_no_line', 'noline')
        check(rows_move(g), f'{tag} 연결하지 못했으면 페이지 줄이 있다'); key(g, 'ESC'); check(closed(g), f'{tag} 닫힌다')

        window('ok', 'update_found', 'found')
        s.mode = 'slow'; key(g, 'ENTER')
        check(dialog(g, text['update_getting']), f'{tag} 받는 창')
        time.sleep(1.5); g.shot(f'update-getting-{build}-{lang}', DIALOG_WINDOW)
        key(g, 'ENTER')
        check(closed(g) and quiet(g, 2) and 'update: cancelled' in g.log(), f'{tag} 받다가 취소하면 다른 창 없이 돌아간다')
        check(tree(g) == before, f'{tag} 취소하면 아무것도 바뀌지 않는다')

        window('ok', 'update_found', 'found2'); s.mode = 'cut'; key(g, 'ENTER')
        check(dialog(g, text['update_no_line']) and tree(g) == before, f'{tag} 받다가 끊기면 연결하지 못했다고 하고 아무것도 바꾸지 않는다')
        key(g, 'ESC'); closed(g)

        window('ok', 'update_found', 'found5'); s.mode = 'tamper'; key(g, 'ENTER')
        check(dialog(g, text['update_bad']) and tree(g) == before, f'{tag} 알린 것과 다른 파일은 깔지 않는다')
        key(g, 'ENTER'); closed(g)

        window('ok', 'update_found', 'found3')
        held = k32.CreateFileW(str(g.dir / 'diavo_lang' / 'en.txt'), 0x80000000, 0, None, 3, 0, None)      # 다른 프로그램이 붙들고 있는 파일
        try:
            key(g, 'ENTER')
            check(dialog(g, text['update_blocked'], 60), f'{tag} 파일을 바꿀 수 없으면 알린다')
            g.shot(f'update-blocked-{build}-{lang}', DIALOG_WINDOW)
        finally:
            k32.CloseHandle(W.HANDLE(held))
        check(tree(g) == before, f'{tag} 바뀐 것은 없다: {sorted(k for k in before | tree(g) if before.get(k) != tree(g).get(k))}')
        key(g, 'ESC'); closed(g)

        window('ok', 'update_found', 'found4'); key(g, 'ENTER')
        check(dialog(g, text['update_done'], 60), f'{tag} 받아 바꾼다')
        g.shot(f'update-done-ask-{build}-{lang}', DIALOG_WINDOW)
        key(g, 'DOWN', 'ENTER')
        check(closed(g), f'{tag} 「나중에」를 고르면 게임이 이어진다')
        requests = list(s.requests); ask(g)
        check(dialog(g, text['update_done']) and s.requests == requests, f'{tag} 바꾼 뒤에는 다시 묻지 않고 「업데이트했습니다」를 보인다')
        key(g, 'ESC')
        check(closed(g) and g.quit() == 0, f'{tag} 정상으로 끝난다')


def run(job):
    try:
        job[0](*job[1:])
    except Exception:
        traceback.print_exc(); check(False, f'{job[0].__name__}{job[1:]}: 끝까지 가지 못했다')


jobs = [(flow, '10', 'ko'), (later,), (off,), (silent,), (join,), (minimised,), (language,), (switched_off,), (half_done,), (tour, '10', 'ko')]
jobs += [(flow, '03', 'ko'), (tour, '03', 'en')] * available('03')
jobs += [(away, 'en'), (screens, '10')] * bool(SAVES)
jobs += [(screens, '03'), (shelved,)] * bool(available('03') and SAVES)
jobs = [j for j in jobs if len(sys.argv) < 2 or j[0].__name__ in sys.argv[1:]]
parallel(run, jobs, int(os.environ.get('AT_ONCE', 3)))
check.done()
