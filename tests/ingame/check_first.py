"""처음 켤 때의 언어 창: 게임보다 먼저 뜨고, 한 번 정하면 다시 뜨지 않는다. 다시 켠 게임은 앞의 것이 끝나기를 기다린다.
업데이트 확인을 켠 채로 타이틀까지 가는 일은 없게 한다. 시험은 GitHub에 접속하지 않는다.
"""
import configparser
import ctypes as C
import ctypes.wintypes as W
import shutil
import sys
import time

from harness import LANG_WINDOW, SLOW, Check, Game, available, ini_text, k32, parallel, u32

check = Check()
KOREAN_UI = C.windll.kernel32.GetUserDefaultUILanguage() & 0x3ff == 0x12      # 첫 창의 커서는 Windows 언어를 따른다


def saved(g):
    path = g.dir / 'diavo_lang' / 'settings.ini'; ini = configparser.ConfigParser()
    if path.exists():
        ini.read_string(ini_text(path)[0])
    return {s: dict(ini[s]) for s in ini.sections()}


def told(g, section, key, value):
    """settings.ini에 그 값이 적힐 때까지 기다린다. PC가 바쁘면 창의 일이 조금 늦다"""
    return g.wait(lambda: saved(g).get(section, {}).get(key) == value, 5, 0.02)


def size(g, cls=None):
    r = W.RECT(); u32.GetClientRect(g.window(cls), C.byref(r)); return r.right, r.bottom


def height(rows, below):
    """언어 rows줄 아래에 선을 긋고 below줄을 둔 창"""
    return 44 + 28 * rows + 13 + 28 * below + 42


def value_of_last_row(g, rows):
    """언어 창 rows번째 줄인 업데이트 확인의 값(◀ 켬 ▶)이 있는 오른쪽 끝"""
    im = g.shot(cls=LANG_WINDOW); top = 44 + 28 * (rows - 1) + 13
    return im.crop((im.width - 100, top, im.width - 6, top + 28)).tobytes()


def title_rows(g):
    """타이틀 메뉴의 첫 줄과 넷째 줄"""
    t = {(x, y): text for x, y, _, _, text in g.texts(0.3)}
    return t.get((45, 40)), t.get((45, 100))


def awareness(g):
    out = C.c_int(-1); C.windll.shcore.GetProcessDpiAwareness(W.HANDLE(g.pi.process), C.byref(out)); return out.value


def measures(g):
    """첫 창이 게임을 바꾸지 않았는지 견줄 것: DPI를 아는 정도, 게임 창의 크기, 효과음이 나는지"""
    loud = max(g.loudness(1.5, lambda: g.tap('DOWN', 'UP', gap=0.4)))
    return awareness(g), size(g), loud > 0.003


MOVE, DOWN, UP = 0x200, 0x201, 0x202


def mouse(g, message, row):
    u32.PostMessageW(g.window(LANG_WINDOW), message, int(message == DOWN), (44 + 28 * row + 14) << 16 | 60)


def click(g, row):
    mouse(g, DOWN, row); mouse(g, UP, row)


def started(g):
    """첫 창이 닫히고 게임 창이 뜰 때까지. 창은 적기 전에 먼저 사라지므로, 창이 없어진 것만 보고 settings.ini를 읽으면 이르다"""
    return g.wait(lambda: not g.window(LANG_WINDOW) and g.window(), 30, 0.02)


def appears(g):
    """언어 창이 뜨면 1. 게임 창이 먼저 뜨면 0"""
    g.wait(lambda: g.window(LANG_WINDOW) or g.window(), 40, 0.05)
    return bool(g.window(LANG_WINDOW))


def not_again(g, say):
    g.start()
    say(not appears(g), '한 번 정하면 다시 뜨지 않는다')
    g.wait_menu()


def first_start(build):
    def say(ok, text):
        return check(ok, f'-{build} {text}')

    with Game(build, 'first', first=True) as g:
        ini = g.dir / 'diavo_lang' / 'settings.ini'
        g.start()
        if not say(appears(g), '설정이 없으면 언어 창이 뜬다'):
            return
        time.sleep(1)
        say(not g.window() and g.frames() == 0, f'게임 창보다 먼저다. 게임은 아직 첫 장면도 시작하지 않았다 (창 {[w[1] for w in g.windows()]}, 장면 {g.frames()})')
        say(not u32.GetWindow(g.window(LANG_WINDOW), 4) and g.title(LANG_WINDOW) == '언어 / 言語 / Language', '주인 창이 없는 언어 창이다')
        say(size(g, LANG_WINDOW)[1] == height(3, 1), f'언어 셋 아래에는 업데이트 확인 한 줄뿐이다 (높이 {size(g, LANG_WINDOW)[1]})')
        say(not ini.exists(), '고르기 전에는 아무것도 적지 않는다')
        g.shot(f'first-{build}', LANG_WINDOW)
        # 줄은 English, 한국어, 日本語, 업데이트 확인. 한국어에서 두 번 내려가면 업데이트 확인이다
        g.press(*['DOWN'] * (2 if KOREAN_UI else 3), 'ENTER')
        say(told(g, 'update', 'check', 'off') and saved(g) == {'update': {'check': 'off'}} and g.window(LANG_WINDOW), f'커서는 Windows 언어의 줄에서 시작한다. 업데이트 확인에서 Enter를 누르면 끔으로 적고 창은 열려 있다 {saved(g)}')
        g.shot(f'first-{build}-off', LANG_WINDOW)
        g.press('LEFT'); on = told(g, 'update', 'check', 'on'); g.press('RIGHT')
        say(on and told(g, 'update', 'check', 'off'), '←→로도 켜고 끈다')
        g.press('UP', 'ENTER')                                             # 업데이트 확인 → 日本語
        say(started(g), '언어를 고르면 닫히고 게임이 켜진다')
        say(saved(g) == {'loader': {'language': 'ja'}, 'update': {'check': 'off'}} and ini.read_bytes()[:2] == b'\xff\xfe', f'고른 것을 적는다. 새 파일은 UTF-16이다 {saved(g)}')
        g.wait_menu()
        say(title_rows(g) == ('冒険に出る', '言語: 日本語') and g.log().count('language: ') == 1 and 'language: ja' in g.log(), f'처음 화면부터 고른 언어다 {title_rows(g)}')
        g.shot(f'first-{build}-title-ja')
        after_window = measures(g)
        g.open_window()
        say(size(g, LANG_WINDOW)[1] == height(3, 2), '일본어의 F9 창에는 업데이트 확인과 지금 확인이 있다')
        g.shot(f'first-{build}-f9-ja', LANG_WINDOW)
        g.press('DOWN', 'ENTER'); on = told(g, 'update', 'check', 'on'); g.press('ENTER')
        say(on and told(g, 'update', 'check', 'off'), 'F9 창의 업데이트 확인은 첫 창에서 끈 값이다')
        g.press('ESC'); g.closed()
        g.begin(); say(g.quit() == 0 and list(g.dir.glob('0*.dat')), '모험을 시작하고 정상으로 끝난다. 저장 파일이 남았다')

        not_again(g, say)
        say(title_rows(g)[1] == '言語: 日本語', '다시 켜도 고른 언어다')
        usual = measures(g)
        say(after_window == usual and usual[2], f'첫 창을 띄운 뒤에도 게임의 DPI 설정, 창 크기, 효과음이 그대로다 {after_window} / {usual}')
        g.quit()

        ini.unlink()                                                       # 저장 파일은 남아 있다
        g.start()
        say(appears(g), '저장 파일이 있어도 설정이 없으면 뜬다')
        g.press(*['DOWN'] * (2 if KOREAN_UI else 3), 'ENTER'); told(g, 'update', 'check', 'off'); time.sleep(0.3)
        off = value_of_last_row(g, 4); g.press('ENTER'); told(g, 'update', 'check', 'on'); time.sleep(0.3); on = value_of_last_row(g, 4)
        g.press('ENTER'); told(g, 'update', 'check', 'off')
        g.press('ESC')
        start = 'ko' if KOREAN_UI else 'en'
        say(started(g) and saved(g) == {'loader': {'language': start}, 'update': {'check': 'off'}}, f'Esc: 처음의 언어로 정해진다 {saved(g)}')
        g.wait_menu()
        if KOREAN_UI:
            say(title_rows(g)[1] == '언어: 한국어', f'처음 화면부터 한국어다 {title_rows(g)}')
            g.open_window(); g.press(*['DOWN'] * 4); time.sleep(0.3)       # English, 한국어, 日本語, 글꼴, 효과음 글자, 업데이트 확인. 그 아래는 지금 확인
            now = value_of_last_row(g, 6); g.shot(f'first-{build}-f9-ko', LANG_WINDOW)
            say(now == off != on, 'F9 창의 업데이트 확인은 첫 창과 같은 값을 같은 모양으로 보여 준다')
            g.press('ESC'); g.closed()
        g.quit()
        not_again(g, say)
        say(g.untouched(), '원본 파일이 그대로다')
        g.quit()


def unknown_language(build):
    def say(ok, text):
        return check(ok, f'-{build} {text}')

    def gone_language(folder):
        (folder / 'diavo_lang' / 'settings.ini').write_text('[loader]\nlanguage=xx\n[update]\ncheck=off\n')

    with Game(build, 'first-unknown', first=True, prepare=gone_language) as g:
        g.start()
        if not say(appears(g), '읽어 들이지 않은 언어가 적혀 있으면 뜬다'):
            return
        time.sleep(0.5); g.shot(f'first-{build}-unknown', LANG_WINDOW)
        mouse(g, UP, 0); time.sleep(0.5)                                    # 파일을 두 번 눌러 켜면 창에는 놓기만 올 수 있다
        say(g.window(LANG_WINDOW) and saved(g)['loader'] == {'language': 'xx'}, f'누른 적 없이 놓기만 하면 아무 일이 없다 {saved(g)}')
        mouse(g, DOWN, 0); mouse(g, UP, 1); time.sleep(0.5)
        say(g.window(LANG_WINDOW) and saved(g)['loader'] == {'language': 'xx'}, f'누른 줄과 다른 줄에서 놓아도 아무 일이 없다 {saved(g)}')
        click(g, 0)                                                        # English
        say(started(g) and saved(g)['loader'] == {'language': 'en'}, f'마우스로 눌러도 정해진다 {saved(g)}')
        g.wait_menu()
        say(title_rows(g) == ('Adventure', 'Language'), f'처음 화면부터 영어다 {title_rows(g)}')         # 「Language: English」는 상자에 넘친다
        g.quit()
        for how, keys in (('X 키', 'X'), ('창 닫기', None), ('마우스를 움직이지 않은 Enter', 'ENTER')):
            gone_language(g.dir); g.start()
            say(appears(g), f'{how}: 창이 뜬다')
            mouse(g, MOVE, 2); mouse(g, MOVE, 2)                            # 창이 마우스 아래에 뜨면 같은 자리의 것이 온다. 커서를 옮기지 않는다
            if keys:
                g.press(keys)
            else:
                u32.PostMessageW(g.window(LANG_WINDOW), 0x10, 0, 0)
            say(started(g) and saved(g)['loader'] == {'language': 'ko' if KOREAN_UI else 'en'}, f'{how}: 처음의 언어로 정해진다 {saved(g)}')
            g.wait_menu(); g.quit()


def waits_for_the_one_before(build):
    """다시 켜기가 하는 일을 시험이 한다. 게임은 같은 데스크톱에 하나만 뜨므로, 새로 켠 것은 앞의 것이 끝날 때까지 첫 명령 전에 기다린다"""
    def say(ok, text):
        return check(ok, f'-{build} {text}')

    with Game(build, 'after') as g:
        g.start().wait_menu()
        first = g.pi.pid
        other = g.spawn(); k32.ResumeThread(other.thread)
        alone = k32.WaitForSingleObject(other.process, SLOW * 1000) == 0
        say(alone, '그냥 하나 더 켜면 게임이 스스로 꺼진다')
        g._release(other)
        second = g.spawn(env={'DIAVO_AFTER': str(first)}); k32.ResumeThread(second.thread)
        time.sleep(4)
        say(k32.WaitForSingleObject(second.process, 0) != 0 and g.alive(), 'DIAVO_AFTER의 프로세스가 도는 동안에는 꺼지지 않고 기다린다')
        second_pid = second.pid; g._release(second)
        u32.PostMessageW(g.window(), 0x10, 0, 0)                          # 앞의 것의 창을 닫는다
        g.follow().wait_menu()
        say(g.pi.pid == second_pid != first and 'ready' in g.log(), '앞의 것이 끝나면 새 게임이 켜져 메뉴까지 간다')
        say(g.quit() == 0 and not g._running(), '창을 닫으면 정상으로 끝나고 남는 프로세스가 없다')


def two_starts(build):
    """처음 켤 때 파일을 두 번 눌러 켜도 언어 창도 게임도 하나다. 게임의 한 번만 켜기는 진입점 뒤라서 첫 창 동안에는 듣지 않는다"""
    def say(ok, text):
        return check(ok, f'-{build} {text}')

    with Game(build, 'two', first=True) as g:
        g.start()
        if not say(appears(g), '언어 창이 뜬다'):
            return
        other = g.spawn(); k32.ResumeThread(other.thread); code = W.DWORD()
        gone = k32.WaitForSingleObject(other.process, 20000) == 0; k32.GetExitCodeProcess(other.process, C.byref(code)); g._release(other)
        say(gone and code.value == 0, f'창이 떠 있을 때 하나 더 켜면 조용히 끝난다 (끝남 {gone}, 코드 {code.value:#x})')
        say(g.window(LANG_WINDOW) and g._running() == [g.pi.pid], '처음의 창과 처음의 것만 남는다')
        click(g, 0)                                                        # English
        say(started(g) and saved(g)['loader'] == {'language': 'en'}, f'처음의 창에서 고른 것이 남는다 {saved(g)}')
        g.wait_menu(); time.sleep(3)
        say(g._running() == [g.pi.pid] and title_rows(g) == ('Adventure', 'Language'), f'게임도 하나다 {g._running()}')
        g.quit()


def renamed(build):
    """게임인지는 내용으로 안다. 이름을 바꾼 diavo.exe도 번역된다"""
    with Game(build, 'renamed', prepare=lambda folder: shutil.copyfile(folder / 'diavo.exe', folder / 'game.exe')) as g:
        g.start(exe='game.exe').wait_menu()
        check(title_rows(g)[1] == '언어: 한국어' and 'ready' in g.log(), f'-{build} 이름을 바꾼 게임도 번역된다 {title_rows(g)}')
        g.quit()


builds = [b for b in ('10', '03') if available(b)]
if not builds:
    print('건너뜀: 원본 게임이 없음'); sys.exit(0)
parallel(lambda job: job[0](job[1]), [(f, b) for f in (first_start, unknown_language, waits_for_the_one_before, two_starts, renamed) for b in builds])
check.done()
