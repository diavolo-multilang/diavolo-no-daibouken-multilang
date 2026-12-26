"""Diavolo-Starter.exe 끝까지 시험.
실제 Diavolo-Starter.exe를 숨긴 데스크톱에서 실행해 세 가지 입력(원본 0.16-10 폴더, CP932 zip,
팬 모음집의 0.16-10 폴더 + 가짜 세이브)을 각각 설치하고, harness로 설치된 게임을 켜서
번역된 타이틀 메뉴와 세이브 보존을 확인한다.
실제 바탕 화면, Downloads, C:\\Games, build/col에는 절대 쓰지 않으며 build/col 안의 파일은 실행하지 않는다.
"""
import contextlib
import ctypes as C
import ctypes.wintypes as W
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import server
from harness import (
    ADDR, Check, Game, ROOT, SOURCES, VK, available, new_job, sha256,
    k32, u32, STARTUPINFO, PROCESS_INFORMATION,
)

STARTER_EXE = ROOT / 'build' / 'Diavolo-Starter.exe'
STARTER_CLASS = 'DiavoStarterWindow'
MSG_GET_STATE = 0x8001       # WM_APP + 1
UI_CONFIRM, UI_DONE, UI_ERROR = 2, 4, 5

check = Check()


def md5_file(path):
    return hashlib.md5(Path(path).read_bytes()).hexdigest()


def make_cp932_zip(src_dir, top_name, out_zip):
    """CP932(Shift-JIS) 이름이고 UTF-8 플래그(0x800)가 꺼진 실제 일본 Windows 형식의 zip을 만든다"""
    files = sorted(p for p in Path(src_dir).rglob('*') if p.is_file())
    parts, cd, offset = [], [], 0
    for f in files:
        rel = f.relative_to(src_dir).as_posix()
        name_bytes = f'{top_name}/{rel}'.encode('cp932')
        raw = f.read_bytes()
        crc = zlib.crc32(raw) & 0xFFFFFFFF
        comp = zlib.compressobj(level=1, wbits=-15)
        packed = comp.compress(raw) + comp.flush()
        lh = struct.pack('<IHHHHHIIIHH', 0x04034b50, 20, 0, 8, 0, 0, crc, len(packed), len(raw), len(name_bytes), 0)
        parts.append(lh); parts.append(name_bytes); parts.append(packed)
        ch = struct.pack('<IHHHHHHIIIHHHHHII', 0x02014b50, 20, 20, 0, 8, 0, 0, crc, len(packed), len(raw),
                         len(name_bytes), 0, 0, 0, 0, 0, offset)
        cd.append(ch); cd.append(name_bytes)
        offset += len(lh) + len(name_bytes) + len(packed)
    cd_bytes = b''.join(cd)
    eocd = struct.pack('<IHHHHIIH', 0x06054b50, 0, 0, len(files), len(files), len(cd_bytes), offset, 0)
    Path(out_zip).write_bytes(b''.join(parts) + cd_bytes + eocd)


def run_starter(input_path, target_dir, desktop_dir, expect_error=False, make_shortcut=False, timeout=60):
    """숨긴 데스크톱에서 실제 Diavolo-Starter.exe를 실행하고 끝날 때까지 조작한다"""
    desk_name = f'diavo-starter-e2e-{os.getpid()}-{int(time.time() * 1000) % 100000}'
    desktop = u32.CreateDesktopW(desk_name, None, None, 0, 0x10000000, None)
    if not desktop:
        raise C.WinError(C.get_last_error())
    job = new_job()
    env = {
        **os.environ,
        'DIAVO_STARTER_DIR': str(target_dir),
        'DIAVO_STARTER_DESKTOP': str(desktop_dir),
        'DIAVO_STARTER_LANG': 'ko',
    }
    block = C.create_unicode_buffer(''.join(f'{k}={v}\0' for k, v in env.items()))
    si = STARTUPINFO(); si.cb = C.sizeof(si); si.desktop = 'WinSta0\\' + desk_name
    pi = PROCESS_INFORMATION()
    cmd = C.create_unicode_buffer(f'"{STARTER_EXE}" "{input_path}"')
    if not k32.CreateProcessW(str(STARTER_EXE), cmd, None, None, False, 0x400, block, str(STARTER_EXE.parent), C.byref(si), C.byref(pi)):
        u32.CloseDesktop(desktop); k32.CloseHandle(job)
        raise C.WinError(C.get_last_error())
    k32.AssignProcessToJobObject(job, pi.process)

    def drive():
        u32.SetThreadDesktop(desktop)
        end = time.time() + timeout
        w = None
        while time.time() < end:
            w = u32.FindWindowExW(None, None, STARTER_CLASS, None)
            if w and u32.IsWindowVisible(w):
                break
            time.sleep(0.03)
        if not w:
            return None, -1
        st = -1
        while time.time() < end:
            st = u32.SendMessageW(w, MSG_GET_STATE, 0, None)
            if st in (UI_CONFIRM, UI_ERROR, UI_DONE):
                break
            time.sleep(0.03)
        if expect_error or st == UI_ERROR:
            u32.PostMessageW(w, 0x10, 0, 0)
            k32.WaitForSingleObject(pi.process, 10000)
            return st, 0
        u32.PostMessageW(w, 0x100, VK['ENTER'], 0)
        while time.time() < end:
            st = u32.SendMessageW(w, MSG_GET_STATE, 0, None)
            if st in (UI_DONE, UI_ERROR):
                break
            time.sleep(0.05)
        if st == UI_DONE and make_shortcut:
            u32.PostMessageW(w, 0x100, VK['DOWN'], 0); time.sleep(0.05)
            u32.PostMessageW(w, 0x100, VK['ENTER'], 0); time.sleep(0.2)
        u32.PostMessageW(w, 0x10, 0, 0)
        k32.WaitForSingleObject(pi.process, 10000)
        code = W.DWORD(99)
        k32.GetExitCodeProcess(pi.process, C.byref(code))
        return st, code.value

    try:
        with ThreadPoolExecutor(1) as pool:
            return pool.submit(drive).result()
    finally:
        k32.TerminateJobObject(job, 0)
        k32.CloseHandle(pi.thread); k32.CloseHandle(pi.process)
        k32.CloseHandle(job); u32.CloseDesktop(desktop)


@contextlib.contextmanager
def open_installed_game(folder, build_key, exe_rel='diavo.exe'):
    """Starter가 설치한 폴더를 복사·삭제 없이 harness.Game으로 연다"""
    g = Game.__new__(Game)
    g.build, g.addr, g.music, g.loader, g.first = build_key, ADDR[build_key], False, True, False
    g.dir = Path(folder)
    g.exe = g.dir / exe_rel
    g.original = {n: sha256(g.dir / n) for n in ('diavo.exe', 'data.dat')}
    g.pi, g.seen, g.job = None, set(), new_job()
    g.desktop_name = f'diavo-e2e-{os.getpid()}-{build_key}'
    g.desktop = u32.CreateDesktopW(g.desktop_name, None, None, 0, 0x10000000, None)
    if not g.desktop:
        raise C.WinError(C.get_last_error())
    try:
        yield g
    finally:
        g.close()
        k32.CloseHandle(g.job)
        u32.CloseDesktop(g.desktop)


def title_rows(g):
    t = {(x, y): text for x, y, _, _, text in g.texts(0.3)}
    return t.get((45, 40)), t.get((45, 100))


def find_collection():
    """코디네이터 체크아웃의 build/col/Diavolo-Collection (읽기 전용). 다른 PC에서는 없을 수 있다"""
    try:
        common = subprocess.run(['git', 'rev-parse', '--git-common-dir'], cwd=ROOT, capture_output=True, text=True, check=True).stdout.strip()
        base = Path(common).resolve().parent
        for cand in (base / 'build' / 'col' / 'Diavolo-Collection',
                     ROOT.parent / 'Diabolo-s-Grand-Adventure' / 'build' / 'col' / 'Diavolo-Collection'):
            if cand.is_dir():
                return cand
    except Exception:
        pass
    return None


def main():
    sys.stdout.reconfigure(line_buffering=True)
    only = set(sys.argv[1:])
    want = lambda k: not only or k in only
    if not STARTER_EXE.exists():
        print('건너뜀: build/Diavolo-Starter.exe가 없음'); return
    if not available('10'):
        print('건너뜀: 원본 게임이 없음'); return

    with tempfile.TemporaryDirectory(prefix='diavo-starter-e2e-') as td:
        tmp = Path(td)
        desk = tmp / 'Desktop'; desk.mkdir()
        col = find_collection()

        # 0. 거절 확인 (암호 zip, RAR, 기존 한글판, 모음집 상위 폴더, SBR 폴더) — 대상 폴더 미생성
        if want('reject'):
            reject_target = tmp / 'ShouldNotExist'
            orig_root = SOURCES['03'].parent
            reject_cases = [
                ('암호 zip (0.16-03)', orig_root / 'ディアボロの大冒険.zip'),
                ('RAR (0.16-10)', orig_root / 'ディアボロの大冒険 0.16 音楽付き.rar'),
                ('기존 한글판', SOURCES['kr']),
            ]
            if col:
                reject_cases += [
                    ('모음집 상위 폴더(여러 게임)', col),
                    ('모음집 SBR 폴더', col / 'SBR'),
                ]
            for label, path in reject_cases:
                if path.exists():
                    st, _ = run_starter(path, reject_target, desk, expect_error=True)
                    check(st == UI_ERROR and not reject_target.exists(), f'거절({label}): 오류 창 표시 및 대상 미생성 (state={st})')

        # 1. 입력 1: 0.16-10 원본 폴더 → 설치 + 바로 가기 → 게임 실행(번역 메뉴 + 세이브) → 두 번째 실행(세이브 보존)
        if want('folder'):
            t_folder = tmp / 'TargetFolder'
            st, rc = run_starter(SOURCES['10'], t_folder, desk, make_shortcut=True)
            check(st == UI_DONE and rc == 0, f'입력1(0.16-10 원본 폴더) 설치 완료 (state={st}, rc={rc})')
            check((desk / '디아볼로의 대모험.lnk').exists(), '바탕 화면 바로 가기 생성')
            check(md5_file(t_folder / 'diavo.exe') == 'cdabc2a2644077cfb11c8f7a36435999', '0.16-10 diavo.exe 원본 MD5 일치')

            with open_installed_game(t_folder, '10') as g:
                g.start().wait_menu()
                rows = title_rows(g)
                check(rows == ('모험 떠나기', '언어: 한국어'), f'입력1(원본 폴더) 한국어 타이틀 메뉴: {rows}')
                g.begin()
                check(g.quit() == 0, '입력1 모험 시작 후 정상 종료')

            saves_before = {p.name: sha256(p) for p in t_folder.glob('0*.dat')}
            ini_path = t_folder / 'diavo_lang' / 'settings.ini'
            ini_before = sha256(ini_path)
            check(bool(saves_before), f'입력1 세이브 생성: {sorted(saves_before)}')

            st, rc = run_starter(SOURCES['10'], t_folder, desk)
            check(st == UI_DONE and rc == 0, f'입력1 두 번째 실행 완료 (state={st}, rc={rc})')
            check({p.name: sha256(p) for p in t_folder.glob('0*.dat')} == saves_before, '두 번째 실행 후 세이브 바이트 동일')
            check(sha256(ini_path) == ini_before, '두 번째 실행 후 settings.ini 바이트 동일')

        # 2. 입력 2: CP932 이름의 zip → 설치 및 입력 zip 불변 + 게임 실행(번역 메뉴)
        if want('zip'):
            zip10 = tmp / 'orig_10_cp932.zip'
            make_cp932_zip(SOURCES['10'], 'ディアボロの大冒険 0.16', zip10)
            zip10_before = sha256(zip10)
            t_zip = tmp / 'TargetZip'
            st, rc = run_starter(zip10, t_zip, desk)
            check(st == UI_DONE and rc == 0, f'입력2(CP932 zip) 설치 완료 (state={st}, rc={rc})')
            check(sha256(zip10) == zip10_before, '입력2 zip 파일 바이트 불변')
            check(md5_file(t_zip / 'diavo.exe') == 'cdabc2a2644077cfb11c8f7a36435999', '입력2 설치된 diavo.exe 원본 MD5 일치')
            with open_installed_game(t_zip, '10') as g:
                g.start().wait_menu()
                rows = title_rows(g)
                check(rows == ('모험 떠나기', '언어: 한국어'), f'입력2(CP932 zip) 한국어 타이틀 메뉴: {rows}')
                check(g.quit() == 0, '입력2 정상 종료')

        # 3. 입력 3: 팬 모음집의 0.16-10 폴더(+ 가짜 세이브) → 복사본에서 헤더 복원, diavo_locale.*/lc\ 제외, 가짜 세이브 복사, 번역 메뉴 실행
        if want('collection'):
            if col and (col / 'diavo-0.16-10').is_dir():
                col_copy = tmp / 'col-10-input'
                shutil.copytree(col / 'diavo-0.16-10', col_copy)
                fake_save = b'FAKE_SAVE_PAYLOAD_FOR_STARTER_E2E_01'
                (col_copy / '01.dat').write_bytes(fake_save)
                (col_copy / '01n.dat').write_bytes(b'FAKE_SAVE_01N')
                in_md5_before = md5_file(col_copy / 'diavo.exe')
                check(in_md5_before == 'f7b8a75dda19c1d21d507cc53d742d0b', f'입력3 래퍼 MD5 확인: {in_md5_before}')

                t_col = tmp / 'TargetCollection10'
                st, rc = run_starter(col_copy, t_col, desk)
                check(st == UI_DONE and rc == 0, f'입력3(모음집 0.16-10 폴더) 설치 완료 (state={st}, rc={rc})')
                check(md5_file(col_copy / 'diavo.exe') == in_md5_before, '입력3 원본 폴더의 diavo.exe는 건드리지 않았다')
                check((t_col / 'diavo.exe').stat().st_size == 7620608 and md5_file(t_col / 'diavo.exe') == 'cdabc2a2644077cfb11c8f7a36435999',
                      '입력3 설치된 복사본이 원본 0.16-10(7,620,608B, MD5 일치)으로 복원되었다')
                for forbidden in ('diavo_locale.dll', 'diavo_locale.ini', 'diavo_locale.tsv', 'lc'):
                    check(not (t_col / forbidden).exists(), f'입력3 {forbidden} 미복사 확인')
                check((t_col / '01.dat').read_bytes() == fake_save and (t_col / '01n.dat').read_bytes() == b'FAKE_SAVE_01N',
                      '입력3 드롭 폴더의 가짜 세이브가 새 대상 폴더로 복사되었다')
                log_text = (t_col / 'diavo_lang' / 'starter.log').read_text(encoding='utf-8')
                check('diavo_locale.dll' in log_text and 'lc\\' in log_text, '입력3 starter.log에 건너뛴 diavo_locale·lc 기록됨')

                # 복원된 0.16-10(원본 MD5 확인 완료!)을 harness로 실행해 한국어 타이틀 메뉴 확인
                (t_col / '01.dat').unlink(); (t_col / '01n.dat').unlink()
                with open_installed_game(t_col, '10') as g:
                    g.start().wait_menu()
                    rows = title_rows(g)
                    check(rows == ('모험 떠나기', '언어: 한국어'), f'입력3(모음집 0.16-10 복원본) 한국어 타이틀 메뉴: {rows}')
                    check(g.quit() == 0, '입력3 정상 종료')

            # 3b. 모음집의 diavo-the-run (0.16-12) 복원 확인 (실행 없이 파일 복원·MD5만 검증)
            if col and (col / 'diavo-the-run').is_dir():
                t_run = tmp / 'TargetCollection12'
                st, rc = run_starter(col / 'diavo-the-run', t_run, desk)
                check(st == UI_DONE and rc == 0, f'모음집 0.16-12(The Run) 복원 설치 완료 (state={st}, rc={rc})')
                check((t_run / 'diavo.exe').stat().st_size == 7643136 and md5_file(t_run / 'diavo.exe') == '6562942706e4bacb95407a1148ac3f09',
                      '모음집 0.16-12 복사본이 원본 0.16-12(7,643,136B, MD5 일치)으로 복원되었다')
                for forbidden in ('diavo_locale.dll', 'diavo_locale.ini', 'diavo_locale.tsv', 'lc'):
                    check(not (t_run / forbidden).exists(), f'모음집 0.16-12 {forbidden} 미복사 확인')

        # 4. 입력 4: 우리 번역·설정·세이브·versions\0.16-03가 이미 들어 있는 0.16-10 폴더
        if want('versions') and available('03'):
            src_v = tmp / 'ExistingWithVersions'
            shutil.copytree(SOURCES['10'], src_v)
            shutil.copytree(ROOT / 'build' / 'dist', src_v, dirs_exist_ok=True)
            ini_v = src_v / 'diavo_lang' / 'settings.ini'
            ini_bytes = b'[loader]\r\nlanguage=ko\r\n[update]\r\ncheck=off\r\n'
            ini_v.write_bytes(ini_bytes)
            save_v = src_v / '01.dat'
            save_bytes = b'EXISTING_TRANSLATED_SAVE_01'
            save_v.write_bytes(save_bytes)
            v03_dir = src_v / 'versions' / '0.16-03'
            shutil.copytree(SOURCES['03'], v03_dir)
            v03_exe_sha = sha256(v03_dir / 'diavo.exe')

            # 4a. 자기 자신 폴더에 다시 놓기 → versions\0.16-03 때문에 거절하지 않고, 세이브·설정·versions\0.16-03 그대로 유지
            st, rc = run_starter(src_v, src_v, desk)
            check(st == UI_DONE and rc == 0, f'입력4a(번역+versions 폴더 제자리 실행) 완료 (state={st}, rc={rc})')
            check(save_v.read_bytes() == save_bytes, '입력4a 기존 세이브 바이트 동일')
            check(ini_v.read_bytes() == ini_bytes, '입력4a 기존 settings.ini 바이트 동일')
            check(sha256(v03_dir / 'diavo.exe') == v03_exe_sha, '입력4a versions\\0.16-03 그대로 유지')

            # 4b. 새 대상 폴더에 놓기 → 주 게임 0.16-10과 세이브만 복사, versions\는 제외, 한국어로 정상 실행
            t_from_v = tmp / 'TargetFromVersions'
            st, rc = run_starter(src_v, t_from_v, desk)
            check(st == UI_DONE and rc == 0, f'입력4b(번역+versions 폴더 → 새 자리) 설치 완료 (state={st}, rc={rc})')
            check(md5_file(t_from_v / 'diavo.exe') == 'cdabc2a2644077cfb11c8f7a36435999', '입력4b 주 게임 0.16-10 MD5 일치')
            check((t_from_v / '01.dat').read_bytes() == save_bytes, '입력4b 드롭 폴더의 세이브가 새 자리로 복사됨')
            check(not (t_from_v / 'versions').exists(), '입력4b versions 폴더는 복사하지 않음')
            (t_from_v / '01.dat').unlink()
            with open_installed_game(t_from_v, '10') as g:
                g.start().wait_menu()
                rows = title_rows(g)
                check(rows == ('모험 떠나기', '언어: 한국어'), f'입력4b 한국어 타이틀 메뉴: {rows}')
                check(g.quit() == 0, '입력4b 정상 종료')

    check.done()


if __name__ == '__main__':
    main()
