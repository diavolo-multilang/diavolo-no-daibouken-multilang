"""버전 고르기 창: versions 폴더의 다른 버전을 고르면 그 폴더에서 켜지고, 세이브는 버전마다 따로 저장된다.
언어와 업데이트 설정은 diavo_lang을 함께 쓰므로 versions 안에서 바꾼 언어가 주 폴더에도 그대로 남는다.
"""
import configparser
import ctypes as C
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import server
from harness import BOX, DIALOG_WINDOW, LANG_WINDOW, ROOT, SOURCES, VK, Check, Game, available, devenv, japanese, sha256
from check_convert import to_three
import analyze

check = Check()
KOREAN_UI = C.windll.kernel32.GetUserDefaultUILanguage() & 0x3ff == 0x12
STRCPY_S = 0x31f49f                 # -10. 지원하지 않는 실행 파일을 만들 때 바꿀 자리
UNIT_EXE = ROOT / 'build' / 'tests' / 'test_settings.exe'       # 작고 창을 띄우지 않는 단위 시험 프로그램


def saved(g):
    path = g.dir / 'diavo_lang' / 'settings.ini'; ini = configparser.ConfigParser()
    if path.exists():
        data = path.read_bytes()
        ini.read_string(data.decode('utf-16' if data.startswith(b'\xff\xfe') else 'mbcs'))
    return {s: dict(ini[s]) for s in ini.sections()}


def copy_game(build, dst):
    """원본 게임 파일만 복사한다. winmm.dll과 diavo_lang은 넣지 않는다"""
    src = SOURCES[build]; dst.mkdir(parents=True, exist_ok=True)
    for n in ('diavo.exe', 'data.dat'):
        shutil.copyfile(src / n, dst / n)
    shutil.copytree(src / 'data', dst / 'data')


def changed_function(folder):
    """strcpy_s의 첫 명령을 뜻이 같은 다른 바이트로 바꿔, 로더가 찾지 못하게 한다"""
    path = folder / 'diavo.exe'; at = analyze.Exe(path).offset(STRCPY_S); b = bytearray(path.read_bytes())
    assert b[at:at + 2] == b'\x8b\xff'
    b[at] = 0x89; path.write_bytes(b)


def wait_chooser(g, timeout=40):
    """버전 창이 뜨면 True, 게임 창이나 안내 상자가 먼저 뜨면 False"""
    g.wait(lambda: g.window(DIALOG_WINDOW) or g.window(LANG_WINDOW) or g.window(BOX) or g.window(), timeout, 0.05)
    return bool(g.window(DIALOG_WINDOW))


def press_dialog(g, *names):
    for n in names:
        if g.window(DIALOG_WINDOW):
            g.post_key(VK[n], DIALOG_WINDOW); time.sleep(0.1)


def title_rows(g):
    t = {(x, y): text for x, y, _, _, text in g.texts(0.3)}
    return t.get((45, 40)), t.get((45, 100))


def dir_snapshot(folder):
    """폴더 바로 아래 파일의 이름과 해시. 주 폴더가 바뀌지 않았는지 견줄 때 쓴다"""
    return {p.name: sha256(p) for p in folder.iterdir() if p.is_file()}


def main_and_other_full():
    """0.16-10 주 폴더 + versions\\0.16-03 시험\\: 창, 선택, 세이브 분리, 커서 기억, 주 폴더 복귀, Esc, 언어 공유"""
    sub_name = '0.16-03 시험'
    sub_rel = f'versions/{sub_name}/diavo.exe'

    def prepare(folder):
        copy_game('03', folder / 'versions' / sub_name)

    with Game('10', 'ver-10', prepare=prepare) as g:
        sub_dir = g.dir / 'versions' / sub_name
        server.cut_off_all(g.dir)                  # start가 하는 일을 먼저 해 두고 견준다
        before_main = dir_snapshot(g.dir)

        # 1. 버전 창이 게임보다 먼저 뜨고, 0.16-03을 고르면 한국어로 켜지며 세이브는 그 폴더에만 생긴다
        g.start()
        if not check(wait_chooser(g), '10→03: 버전 창이 먼저 뜬다'):
            return
        time.sleep(0.5)
        check(not g.window() and g.frames() == 0, f'10→03: 게임은 아직 시작하지 않았다 (창 {[w[1] for w in g.windows()]}, 장면 {g.frames()})')
        check(g.title(DIALOG_WINDOW) == '버전 고르기', f'10→03: 창 제목 ({g.title(DIALOG_WINDOW)!r})')
        g.shot('versions-10-ko', DIALOG_WINDOW)

        press_dialog(g, 'DOWN', 'ENTER')
        g.follow(exe=sub_rel, build='03')
        check(not g.window(DIALOG_WINDOW) and not g.window(BOX), '10→03: versions 안에서 버전 창도 안내 상자도 뜨지 않는다')
        g.wait_menu()
        check(title_rows(g) == ('모험 떠나기', '언어: 한국어'), f'10→03: -03이 한국어로 켜졌다 {title_rows(g)}')
        check((sub_dir / 'winmm.dll').exists() and sha256(sub_dir / 'winmm.dll') == sha256(g.dir / 'winmm.dll'), '10→03: 우리 winmm.dll이 복사되었다')
        check(saved(g).get('versions', {}).get('last') == f'{sub_name}\\diavo.exe', f'10→03: 선택한 버전을 기억한다 {saved(g)}')
        g.begin()
        check(g.quit() == 0, '10→03: 모험을 시작하고 정상으로 끝난다')
        check(bool(list(sub_dir.glob('0*.dat'))), f'10→03: 세이브가 버전 폴더에 생겼다 {[p.name for p in sub_dir.glob("0*.dat")]}')
        check(not list(g.dir.glob('0*.dat')), '10→03: 주 폴더에는 세이브가 없다')
        check(dir_snapshot(g.dir) == before_main and g.untouched(), '10→03: 주 폴더 파일이 하나도 바뀌지 않았다')

        # 2. 다음 실행은 커서가 0.16-03에 있어 Enter만으로 켜진다. 안에서 바꾼 언어는 주 폴더에도 이어진다
        g.start()
        if not check(wait_chooser(g), '기억: 다시 켜도 버전 창이 뜬다'):
            return
        time.sleep(0.3); g.shot('versions-10-cursor', DIALOG_WINDOW)
        press_dialog(g, 'ENTER')
        g.follow(exe=sub_rel, build='03').wait_menu()
        check(title_rows(g) == ('모험 떠나기', '언어: 한국어'), '기억: Enter만으로 직전의 -03이 켜졌다')
        check(g.speak('en'), '언어 공유: versions 안에서 영어로 바꾼다')
        check(title_rows(g) == ('Adventure', 'Language'), f'언어 공유: -03이 영어로 바뀌었다 {title_rows(g)}')
        g.quit()

        # 3. 주 폴더로 돌아오면 영어 창으로 뜨고, 주 폴더 게임도 영어로 켜지며 선택이 기억된다
        g.start()
        if not check(wait_chooser(g), '주 게임: 버전 창이 뜬다'):
            return
        check(g.title(DIALOG_WINDOW) == 'Choose a version', f'언어 공유: 버전 창도 영어다 ({g.title(DIALOG_WINDOW)!r})')
        g.shot('versions-10-en', DIALOG_WINDOW)
        press_dialog(g, 'UP', 'ENTER')
        check(g.wait(lambda: not g.window(DIALOG_WINDOW) and g.window(), 30, 0.05), '주 게임: 고르면 바로 켜진다')
        g.wait_menu()
        check(title_rows(g) == ('Adventure', 'Language'), f'언어 공유: 주 폴더 게임도 영어다 {title_rows(g)}')
        check(saved(g).get('versions', {}).get('last') == '', f'주 게임: 빈 값으로 기억한다 {saved(g)}')
        g.quit()

        # 4. 다시 켜면 주 게임이 커서에 있어 Enter만으로 주 게임이 켜진다
        g.start()
        if not check(wait_chooser(g), '주 게임 기억: 버전 창이 뜬다'):
            return
        pid = g.pi.pid
        press_dialog(g, 'ENTER')
        check(g.wait(lambda: not g.window(DIALOG_WINDOW) and g.window(), 30, 0.05), '주 게임 기억: Enter만으로 주 게임이 켜진다')
        check(g.pi.pid == pid, '주 게임 기억: 다른 프로세스를 켜지 않았다')
        g.wait_menu(); g.quit()

        # 5. Esc는 아무 게임도 켜지 않고 바로 끝난다
        g.start()
        if not check(wait_chooser(g), 'Esc: 버전 창이 뜬다'):
            return
        press_dialog(g, 'ESC')
        code = g.ended(15)
        check(code == 0 and not g._running(), f'Esc: 게임 없이 정상 종료한다 (코드 {code}, 남은 프로세스 {g._running()})')


def reverse_direction():
    """반대 방향: 0.16-03 주 폴더 + versions\\0.16-10 시험\\"""
    sub_name = '0.16-10 시험'
    sub_rel = f'versions/{sub_name}/diavo.exe'

    def prepare(folder):
        copy_game('10', folder / 'versions' / sub_name)

    with Game('03', 'ver-03', prepare=prepare) as g:
        sub_dir = g.dir / 'versions' / sub_name
        server.cut_off_all(g.dir)                  # start가 하는 일을 먼저 해 두고 견준다
        before_main = dir_snapshot(g.dir)
        g.start()
        if not check(wait_chooser(g), '03→10: 버전 창이 먼저 뜬다'):
            return
        time.sleep(0.3); g.shot('versions-03-ko', DIALOG_WINDOW)
        press_dialog(g, 'DOWN', 'ENTER')
        g.follow(exe=sub_rel, build='10').wait_menu()
        check(title_rows(g) == ('모험 떠나기', '언어: 한국어'), f'03→10: -10이 한국어로 켜졌다 {title_rows(g)}')
        g.begin()
        check(g.quit() == 0, '03→10: 모험을 시작하고 정상으로 끝난다')
        check(bool(list(sub_dir.glob('0*.dat'))) and not list(g.dir.glob('0*.dat')), '03→10: 세이브는 -10 폴더에만 생겼다')
        check(dir_snapshot(g.dir) == before_main and g.untouched(), '03→10: 주 폴더가 그대로다')


def nothing_to_choose():
    """versions 폴더가 없거나 비어 있으면 버전 창이 뜨지 않는다"""
    with Game('10', 'ver-none') as g:
        g.start()
        check(not wait_chooser(g) and bool(g.window()), 'versions 없음: 창 없이 바로 게임이 켜진다')
        g.wait_menu(); g.quit()

        (g.dir / 'versions').mkdir()
        g.start()
        check(not wait_chooser(g) and bool(g.window()), '빈 versions: 창 없이 바로 게임이 켜진다')
        g.wait_menu(); g.quit()

        empty_sub = g.dir / 'versions' / '잡동사니'; empty_sub.mkdir()
        (empty_sub / 'readme.txt').write_text('hello', encoding='utf-8')
        (empty_sub / 'tool.exe').write_bytes(b'x')
        g.start()
        check(not wait_chooser(g) and bool(g.window()), 'diavo*.exe 없음: 창 없이 바로 게임이 켜진다')
        g.wait_menu(); g.quit()


def unsupported_and_foreign_dll():
    """지원하지 않는 실행 파일은 안내창 없이 켜지고, 남의 winmm.dll은 바이트 그대로 남는다"""
    if not UNIT_EXE.exists():
        check(False, f'단위 시험 프로그램이 없다: {UNIT_EXE}')
        return
    probe_log = Path(tempfile.gettempdir()) / 'diavo-settings-시험' / 'log.txt'
    foreign_bytes = b'someone else winmm.dll bytes 1234567890'

    def prepare(folder):
        # 1) 작은 단위 시험 프로그램을 versions\0.15\diavo.exe로 둔다
        v15 = folder / 'versions' / '0.15'; v15.mkdir(parents=True)
        shutil.copyfile(UNIT_EXE, v15 / 'diavo.exe')
        # 2) 실제로 winmm.dll을 올리는 미지원 게임(고친 diavo.exe)도 versions\0.15-game\에 둔다
        vgame = folder / 'versions' / '0.15-game'
        copy_game('10', vgame); changed_function(vgame)
        # 3) 남의 winmm.dll이 들어 있는 버전 폴더
        vfor = folder / 'versions' / '남의 dll'; vfor.mkdir(parents=True)
        shutil.copyfile(UNIT_EXE, vfor / 'diavo.exe')
        (vfor / 'winmm.dll').write_bytes(foreign_bytes)

    with Game('10', 'ver-unsup', prepare=prepare) as g:
        # 정렬 순서: 0=0.16-10, 1=0.15, 2=0.15-game, 3=남의 dll
        # 1) 단위 시험 프로그램(versions\0.15\diavo.exe)이 안내창 없이 실행되고 끝난다
        if probe_log.exists():
            probe_log.unlink()
        g.start()
        if not check(wait_chooser(g), '미지원 exe: 버전 창이 뜬다'):
            return
        press_dialog(g, 'DOWN', 'ENTER')
        code = g.ended(15)
        end = time.time() + 10
        while time.time() < end and (not probe_log.exists() or g._running()):
            time.sleep(0.05)
        ran = probe_log.exists()
        check(code == 0 and ran and not g._running(), f'미지원 exe(단위 시험): 안내창 없이 실행되었다 (부모 코드 {code}, 실행 흔적 {ran})')
        check((g.dir / 'versions' / '0.15' / 'winmm.dll').exists(), '미지원 exe(모르는 판): winmm.dll을 복사했다')

        # 2) winmm.dll을 올리는 미지원 diavo.exe도 versions 안에서는 안내창(#32770) 없이 켜진다
        g.start()
        if not check(wait_chooser(g), '미지원 게임: 버전 창이 뜬다'):
            return
        press_dialog(g, 'DOWN', 'ENTER')                                # 커서는 1(0.15) → 2(0.15-game)
        g.follow(exe='versions/0.15-game/diavo.exe', build='10')
        g.wait(lambda: g.window(BOX) or g.window(), 40, 0.05)
        check(not g.window(BOX) and not g.window(DIALOG_WINDOW), '미지원 게임: 안내창도 버전 창도 없이 켜진다')
        g.wait_menu()
        check(g.changed_code() == [] and 'not supported' in g.log(), '미지원 게임: 코드는 그대로고 기록에는 남는다')
        g.quit()

        # 3) 남의 winmm.dll은 바이트까지 그대로 두고 기록에 남긴 뒤 실행한다
        if probe_log.exists():
            probe_log.unlink()
        g.start()
        if not check(wait_chooser(g), '남의 dll: 버전 창이 뜬다'):
            return
        press_dialog(g, 'DOWN', 'ENTER')                                # 커서는 2(0.15-game) → 3(남의 dll)
        code = g.ended(15)
        end = time.time() + 10
        while time.time() < end and (not probe_log.exists() or g._running()):
            time.sleep(0.05)
        ran = probe_log.exists()
        after_bytes = (g.dir / 'versions' / '남의 dll' / 'winmm.dll').read_bytes()
        check(after_bytes == foreign_bytes, '남의 dll: 바이트까지 그대로 남았다')
        check(code == 0 and ran and not g._running(), f'남의 dll: 복사 실패 뒤에도 실행된다 (부모 코드 {code}, 실행 흔적 {ran})')
        check('winmm.dll not copied' in g.log() and ':\\' not in g.log(), '남의 dll: 실패를 기록하고 전체 경로는 적지 않는다')


def unsupported_main_and_no_translations():
    """주 게임이 미지원 판이어도 버전 창은 뜨고, 번역 파일이 아예 없으면 버전 창이 뜨지 않는다"""
    def prepare_unsup_main(folder):
        changed_function(folder)
        copy_game('03', folder / 'versions' / '0.16-03')
        (folder / 'diavo_lang' / 'settings.ini').write_text('[update]\ncheck=off\n', encoding='utf-8')

    with Game('10', 'ver-unsup-main', first=True, prepare=prepare_unsup_main) as g:
        # 1) 설정에 언어가 없어도 미지원 주 게임에서는 첫 언어 창 대신 버전 창이 Windows 언어로 뜬다
        g.start()
        if not check(wait_chooser(g), '미지원 주 게임: 첫 언어 창이나 안내 상자보다 먼저 버전 창이 뜬다'):
            return
        want_title = '버전 고르기' if KOREAN_UI else 'Choose a version'
        check(g.title(DIALOG_WINDOW) == want_title, f'미지원 주 게임: 창 제목이 Windows 언어와 맞다 ({g.title(DIALOG_WINDOW)!r})')
        g.shot('versions-unsup-main', DIALOG_WINDOW)
        press_dialog(g, 'DOWN', 'ENTER')                                # 0.16-03 선택
        g.follow(exe='versions/0.16-03/diavo.exe', build='03')
        # 0.16-03은 지원 버전이고 아직 언어가 안 정해졌으므로 첫 언어 창이 뜬다
        check(g.wait(lambda: g.window(LANG_WINDOW), 40, 0.05) and not g.window(BOX), '미지원 주 게임→지원 판: 안내창 없이 넘어와 첫 언어 창이 뜬다')
        g.press('ENTER')
        check(g.wait(lambda: not g.window(LANG_WINDOW) and g.window(), 30, 0.05), '미지원 주 게임→지원 판: 첫 언어 창이 닫히고 게임이 켜진다')
        g.wait_menu()
        check(title_rows(g)[1] == ('언어: 한국어' if KOREAN_UI else 'Language'), f'미지원 주 게임→지원 판: 고른 언어로 켜졌다 {title_rows(g)}')
        g.quit()

        # 2) 미지원 주 게임 자체를 고르면 그때서야 미지원 안내창이 뜬다
        g.start()
        if not check(wait_chooser(g), '미지원 주 게임 재시작: 버전 창이 뜬다'):
            return
        press_dialog(g, 'UP', 'ENTER')                                  # 주 폴더 게임(0번 줄)
        notice = g.notice(30)
        check(notice and '지원하지 않는' in notice, f'미지원 주 게임 선택: 그때 안내창이 뜬다 ({(notice or "").splitlines()[:1]})')
        if notice:
            g.dismiss(); g.wait_menu(); g.quit()

    # 3) 번역 파일이 전혀 없으면 versions가 있어도 버전 창을 띄우지 않고 번역 없음 안내를 띄운다
    def prepare_no_trans(folder):
        shutil.rmtree(folder / 'diavo_lang')
        copy_game('03', folder / 'versions' / '0.16-03')

    with Game('10', 'ver-notrans', prepare=prepare_no_trans) as g:
        g.start()
        check(not wait_chooser(g), '번역 없음: 버전 창이 뜨지 않는다')
        notice = g.notice(15)
        check(notice and '번역 파일' in notice, f'번역 없음: 번역 없음 안내창이 뜬다 ({(notice or "").splitlines()[:1]})')
        if notice:
            g.dismiss(); g.wait_menu(); g.quit()


def esc_leaves_other_saves():
    """주 폴더의 세이브가 다른 버전의 것이어도, 버전 창에서 Esc를 누르면 손대지 않는다. 고르기 전에는 세이브를 바꾸지 않는다"""
    if not devenv.SAVES.exists():
        print('건너뜀: -10 세이브가 없음'); return
    saves = {p.name: p for p in devenv.SAVES.glob('0*.dat')}
    with Game('03', 'ver-esc', saves=saves, prepare=lambda d: copy_game('10', d / 'versions' / '0.16-10 시험')) as g:
        files = lambda: {p.name: p.read_bytes() for p in g.dir.glob('0*.dat')}
        before, kept = files(), g.dir / 'diavo_lang' / 'saves'
        g.start()
        check(wait_chooser(g) and g.title(DIALOG_WINDOW) == '버전 고르기', f'Esc: 버전 창이 먼저 뜬다 ({g.title(DIALOG_WINDOW)!r})')
        press_dialog(g, 'ESC')
        check(g.ended(15) == 0, 'Esc: 게임 없이 끝난다')
        check(files() == before and not kept.exists(), f'Esc: 다른 버전의 세이브를 바꾸지도 남기지도 않는다 {[n for n in before if files().get(n) != before[n]]}')
        g.start()                                                       # 주 게임을 고르면 그때 바꾼다
        wait_chooser(g); press_dialog(g, 'ENTER')
        check(g.wait(lambda: kept.exists(), 30, 0.05), '주 게임을 고르면 그때 세이브를 바꾼다')
        time.sleep(0.5); press_dialog(g, 'ENTER'); g.wait_menu()
        check(g.quit() == 0, '정상으로 끝난다')


def stand_in_locale(dst):
    """우리가 만든 diavo_locale.dll. 함수 하나를 내보내고 0을 돌려준다. 프로젝트와 같은 32비트 컴파일러로 만든다"""
    work = Path(tempfile.mkdtemp(prefix='diavo-locale-'))
    try:
        src = work / 'stand_in.c'
        src.write_text('__declspec(dllexport) int diavo_locale_stand_in(void) { return 0; }\n', encoding='ascii')
        subprocess.run([str(devenv.TOOLCHAIN / 'i686-w64-mingw32-clang.exe'), '-std=c11', '-O2', '-shared', '-o', str(dst), str(src)],
                       check=True, capture_output=True)
    finally:
        shutil.rmtree(work, ignore_errors=True)


def add_locale_import(path):
    """실행 파일 끝에 섹션을 하나 붙여 diavo_locale.dll의 diavo_locale_stand_in을 가져오게 한다. 원래 가져오기 항목과 코드는 그대로다"""
    up = lambda x, a: (x + a - 1) // a * a
    b = bytearray(path.read_bytes()); exe = analyze.Exe(path)
    pe = struct.unpack_from('<I', b, 0x3c)[0]; opt = pe + 24
    count, opt_size = struct.unpack_from('<H', b, pe + 6)[0], struct.unpack_from('<H', b, pe + 20)[0]
    align, falign = struct.unpack_from('<II', b, opt + 32)
    rows, at = [], exe.offset(struct.unpack_from('<I', b, opt + 96 + 8)[0])      # 가져오기 표: 끝의 빈 항목 전까지
    while bytes(b[at:at + 20]) != bytes(20):
        rows.append(bytes(b[at:at + 20])); at += 20
    n, va = len(rows), up(max(v + s for v, s, _, _ in exe.sections.values()), align)
    fn, dll = b'diavo_locale_stand_in', b'diavo_locale.dll'
    D = (n + 2) * 20; ilt, iat, hint = D, D + 8, D + 16                   # 항목 n개 + 새 항목 + 빈 항목
    dll_at = hint + 2 + len(fn) + 1
    body = bytearray(dll_at + len(dll) + 1)
    body[:n * 20] = b''.join(rows)
    struct.pack_into('<5I', body, n * 20, va + ilt, 0, 0, va + dll_at, va + iat)
    struct.pack_into('<II', body, ilt, va + hint, 0); struct.pack_into('<II', body, iat, va + hint, 0)
    body[hint + 2:hint + 2 + len(fn)] = fn; body[dll_at:dll_at + len(dll)] = dll
    raw_at, raw_size, hdr = up(len(b), falign), up(len(body), falign), opt + opt_size + count * 40
    assert bytes(b[hdr:hdr + 40]) == bytes(40) and hdr + 40 <= min(r for _, _, r, _ in exe.sections.values() if r), '섹션 표에 빈 자리가 없다'
    struct.pack_into('<8sIIIIIIHHI', b, hdr, b'.dlocale', len(body), va, raw_size, raw_at, 0, 0, 0, 0, 0xC0000040)
    b += bytes(raw_at - len(b)) + bytes(body) + bytes(raw_size - len(body))
    struct.pack_into('<H', b, pe + 6, count + 1)
    struct.pack_into('<I', b, opt + 56, up(va + len(body), align))           # SizeOfImage
    struct.pack_into('<II', b, opt + 96 + 8, va, D)                          # 가져오기 표의 위치와 크기
    path.write_bytes(b)


def other_translation_loader():
    """diavo_locale.dll(다른 번역 로더)이 이미 올라온 실행 파일은 로더가 아무것도 하지 않는다. 창도, 고치기도, 설정도, 세이브 변환도 없이 원래 게임으로 켜진다"""
    chunks = sorted(devenv.SAVES.glob('0[1-3].dat'))
    if not chunks:
        print('건너뜀: -10 세이브가 없음'); return

    def prepare(folder):
        locale = folder / 'versions' / 'locale'
        copy_game('10', locale)
        add_locale_import(locale / 'diavo.exe')
        stand_in_locale(locale / 'diavo_locale.dll')
        (locale / chunks[0].name).write_bytes(to_three(chunks[0].read_bytes()))      # -03 모양의 세이브

    with Game('03', 'ver-locale', prepare=prepare) as g:
        locale = g.dir / 'versions' / 'locale'; save = locale / chunks[0].name; before = save.read_bytes()
        g.start()
        if not check(wait_chooser(g), '다른 번역: 버전 창이 뜬다'):
            return
        press_dialog(g, 'DOWN', 'ENTER')                                  # 커서는 0(주 게임) → 1(locale)
        g.follow(exe='versions/locale/diavo.exe', build='10')
        g.wait(lambda: g.window(BOX) or g.window(DIALOG_WINDOW) or g.window(), 40, 0.05)
        check(not g.window(BOX) and not g.window(DIALOG_WINDOW), '다른 번역: 변환 창이나 안내창이 뜨지 않는다')
        press_dialog(g, 'ENTER')                                          # 창이 떴다면 닫고 이어서 본다
        g.wait_menu()
        log = g.log(); told = 'another translation (diavo_locale.dll) is in use: nothing changed' in log
        check(told and not any(line.strip().endswith('ready') for line in log.splitlines()), '다른 번역: 기록에 그 한 줄만 있고 준비됨이라고 적지 않는다')
        if not told:
            print('     기록 끝:', log.splitlines()[-4:])
        check(save.read_bytes() == before, '다른 번역: -03 세이브를 바이트 그대로 둔다')
        check(not (g.dir / 'diavo_lang' / 'saves').exists(), '다른 번역: 세이브 백업 폴더도 만들지 않는다')
        check(g.changed_code() == [] and japanese([t for *_, t in g.texts(0.3)]), '다른 번역: 원래 코드 그대로 일본어 타이틀이 나온다')
        g.post_key(VK['F9']); time.sleep(1)
        check(not g.window(LANG_WINDOW) and 'F9' not in g.title(), '다른 번역: F9를 눌러도 아무것도 뜨지 않는다')
        check(g.quit() == 0, '다른 번역: 정상으로 끝난다')


CASES = {
    'locale': other_translation_loader,
    'esc': esc_leaves_other_saves,
    'main': main_and_other_full,
    'reverse': reverse_direction,
    'none': nothing_to_choose,
    'unsup': unsupported_and_foreign_dll,
    'unsup_main': unsupported_main_and_no_translations,
}

if not (available('10') and available('03')):
    print('건너뜀: 원본 게임(0.16-10, 0.16-03)이 없음'); sys.exit(0)
wanted = sys.argv[1:] or list(CASES)
for name in wanted:
    CASES[name]()
check.done()
