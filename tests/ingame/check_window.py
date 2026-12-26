"""F9 창: 열고 닫기, 언어와 글꼴과 효과음 글자 고르기, 업데이트 확인 켜고 끄기, 게임이 멈추는지, 키가 게임으로 새지 않는지"""
import configparser
import ctypes as C
import ctypes.wintypes
import os
import sys
import time

from harness import LANG_WINDOW, VK, Check, Game, available, u32

check = Check()
BUILD = sys.argv[1] if len(sys.argv) > 1 else '10'
TITLE_LINE = {'10': 0x15ffc8, 'run': 0x161168}[BUILD]      # 타이틀 메뉴 첫 줄의 주소를 넘기는 자리
if not available(BUILD):
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)


def text(g):
    return g.read_at(g.u32(TITLE_LINE), 24).split(b'\0')[0]     # 타이틀 메뉴 첫 줄


def height(g):
    r = C.wintypes.RECT(); u32.GetWindowRect(g.window(LANG_WINDOW), C.byref(r)); return r.bottom - r.top


def saved(g):
    """settings.ini에 적힌 것. {'font': {'ko': …}, …}"""
    ini = configparser.ConfigParser(); ini.read(g.dir / 'diavo_lang' / 'settings.ini'); return {s: dict(ini[s]) for s in ini.sections()}


with Game(BUILD, f'window-{os.getpid()}') as g:
    g.start().wait_menu()
    korean = text(g)
    g.post_key(VK['F9'], repeat=True); time.sleep(0.3)
    check(not g.window(LANG_WINDOW), '눌린 채 되풀이되는 F9로는 열리지 않는다')

    check(g.open_window(), 'F9를 누르면 언어 창이 뜬다')
    g.shot('window-ko', LANG_WINDOW)
    check(g.title(LANG_WINDOW) == '언어 / 言語 / Language', '창 제목: ' + g.title(LANG_WINDOW))
    time.sleep(0.2); before = g.frames(); time.sleep(0.5)
    check(g.frames() == before, '창이 떠 있는 동안 게임이 멈춘다')
    g.press('ESC')
    check(g.closed() and text(g) == korean, 'Esc: 닫히고 언어는 그대로다')
    check(g.wait(lambda: g.frames() > before + 5, 3), '닫으면 게임이 다시 움직인다')

    for name in ('X', 'F9'):
        g.open_window(); g.press(name)
        check(g.closed() and text(g) == korean, f'{name}: 닫히고 언어는 그대로다')
    g.open_window(); u32.PostMessageW(g.window(LANG_WINDOW), 0x10, 0, 0)
    check(g.closed() and text(g) == korean and g.alive(), '창 닫기(Alt+F4): 언어 창만 닫힌다')

    # ---- 마우스: 셋째 줄까지가 English, 한국어, 日本語 ----
    at = lambda row: (44 + 28 * row + 14) << 16 | 60
    g.open_window(); h = g.window(LANG_WINDOW)
    u32.PostMessageW(h, 0x200, 0, at(0)); u32.PostMessageW(h, 0x200, 0, at(0)); g.press('ENTER')
    check(g.closed() and text(g) == korean, '마우스가 움직이지 않으면 커서가 옮겨 가지 않는다')
    g.open_window(); h = g.window(LANG_WINDOW)
    u32.PostMessageW(h, 0x202, 0, at(0)); time.sleep(0.3)
    check(g.window(LANG_WINDOW) and text(g) == korean, '누른 적 없이 놓기만 하면 아무 일이 없다')
    u32.PostMessageW(h, 0x201, 1, at(0)); u32.PostMessageW(h, 0x202, 0, at(2)); time.sleep(0.3)
    check(g.window(LANG_WINDOW) and text(g) == korean, '누른 줄과 다른 줄에서 놓아도 아무 일이 없다')
    g.press('ESC'); g.closed()

    # ---- 글꼴과 효과음 글자: 언어 아래의 두 줄. 바꿔도 창은 열려 있다 ----
    g.open_window(); check(height(g) == 44 + 28 * 3 + 13 + 28 * 4 + 42, f'한국어에서는 언어 셋 아래에 네 줄이 더 있다 (높이 {height(g)})')
    seen = []
    for key in ('DOWN', 'DOWN', 'RIGHT', 'RIGHT', 'RIGHT', 'LEFT', 'ENTER', 'Z'):
        g.press(key); time.sleep(0.15); seen.append(saved(g).get('font', {}).get('ko')); g.shot(f'window-font-{len(seen)}', LANG_WINDOW)
    otf, nanum, gmarket = 'hangul.otf', 'NanumSquareB.ttf', 'GmarketSansTTFMedium.ttf'
    check(seen == [None, None, nanum, gmarket, otf, gmarket, otf, nanum] and g.window(LANG_WINDOW), f'→, Enter, Z는 다음 글꼴, ←는 앞 글꼴이고 창은 열려 있다 {seen}')
    seen = []
    for key in ('DOWN', 'LEFT', 'RIGHT', 'Z'):
        g.press(key); time.sleep(0.15); seen.append(saved(g).get('effects', {}).get('ko')); g.shot(f'window-effects-{len(seen)}', LANG_WINDOW)
    check(seen == [None, 'ja', 'ko', 'ja'] and g.window(LANG_WINDOW), f'효과음 글자도 같다 {seen}')
    y = 44 + 28 * 3 + 13 + 28 + 10; h = g.window(LANG_WINDOW)
    u32.PostMessageW(h, 0x200, 0, y << 16 | 60); u32.PostMessageW(h, 0x201, 1, y << 16 | 60); u32.PostMessageW(h, 0x202, 0, y << 16 | 60); time.sleep(0.2)
    check(saved(g)['effects'] == {'ko': 'ko'} and g.window(LANG_WINDOW), '마우스로 눌러도 바뀌고 창은 열려 있다')
    y -= 28 + 14; u32.PostMessageW(h, 0x201, 1, y << 16 | 60); u32.PostMessageW(h, 0x202, 0, y << 16 | 60); time.sleep(0.2)
    check(g.window(LANG_WINDOW) and text(g) == korean, '줄 사이의 선을 눌러도 아무 일이 없다')
    seen = []
    for key in ('DOWN', 'ENTER', 'LEFT', 'RIGHT', 'Z'):
        g.press(key); time.sleep(0.15); seen.append(saved(g)['update']['check'])
    check(seen == ['off', 'on', 'off', 'on', 'off'] and g.window(LANG_WINDOW), f'업데이트 확인은 Enter, Z, ←→로 켜고 끄며 바로 적는다. 창은 열려 있다 {seen}')
    y += 28 * 2 + 14; seen = []
    for _ in range(2):
        u32.PostMessageW(h, 0x201, 1, y << 16 | 60); u32.PostMessageW(h, 0x202, 0, y << 16 | 60); time.sleep(0.2); seen.append(saved(g)['update']['check'])
    check(seen == ['on', 'off'] and g.window(LANG_WINDOW), f'업데이트 확인은 마우스로 눌러도 된다 {seen}')
    g.press('DOWN', 'UP', 'ESC'); check(g.closed() and text(g) == korean, 'Esc로 닫으면 고른 것은 그대로고 언어도 그대로다')

    state, cursor = g.state(), g.u32(g.addr['cursor'])
    g.open_window(); g.press('DOWN', 'ENTER')
    check(g.closed() and text(g) == '冒険に出る'.encode('cp932'), '↓ Enter: 일본어로 바뀐다')
    time.sleep(0.5); g.shot('window-after-ja')
    check((g.state(), g.u32(g.addr['cursor'])) == (state, cursor), '창에서 누른 Enter가 게임 메뉴를 움직이지 않는다')

    g.open_window(); g.shot('window-ja', LANG_WINDOW); check(height(g) == 44 + 28 * 3 + 13 + 28 * 2 + 42, '일본어에서는 언어 아래에 업데이트 확인과 지금 확인만 있다'); g.press('RIGHT', 'LEFT', 'ENTER')
    check(g.closed() and text(g) == '冒険に出る'.encode('cp932'), '처음 선택은 지금 언어다')
    g.open_window(); g.press('DOWN', 'DOWN', 'DOWN', 'Z')
    check(g.closed() and text(g) == b'Adventure', '맨 아랫줄에서 아래로 넘어가면 처음으로 돌아오고, 게임처럼 Z로도 고른다')
    g.open_window(); g.shot('window-en', LANG_WINDOW); g.press('ESC'); g.closed()

    g.open_window(); h = g.window(LANG_WINDOW)
    row = 2; x, y = 60, 44 + 28 * row + 10                    # 셋째 줄 가운데쯤
    u32.PostMessageW(h, 0x200, 0, y << 16 | x); u32.PostMessageW(h, 0x201, 1, y << 16 | x); u32.PostMessageW(h, 0x202, 0, y << 16 | x)
    check(g.closed() and text(g) == '冒険に出る'.encode('cp932'), '마우스로 누르면 바뀐다')
    check(g.alive() and g.state() == state, '게임은 메뉴 그대로 살아 있다')
check.done()
