"""게임을 실제로 켜는 시험의 공용 도구.

원본은 사용자의 Downloads 폴더에서 읽기만 하고, 임시 폴더의 복사본을 실행한다.
창은 보이지 않는 별도 데스크톱에 만들고 소리를 끈다. 키는 게임 프로세스의 메모리에 직접 넣는다.
음악은 따로 달라고 할 때만 켠다. 음악을 트는 게임이 여럿이면 원본도 서로 음악 장치를 기다리느라 몇십 초씩 멈춘다.
게임은 시험마다의 작업 개체(job)에 넣는다. 게임이 스스로 다시 켠 것까지 함께 끝나고, 시험이 도중에 죽어도 남지 않는다.
"""
import ctypes as C
import ctypes.wintypes as W
import hashlib
import os
import re
import shutil
import stat
import struct
import sys
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import devenv
import server

DIST = ROOT / 'build' / 'dist'
SLOW = 40                       # 초. PC가 바쁘면 끈 게임이 완전히 끝나기까지 15초 넘게 걸린다. 그 전에는 폴더를 지울 수 없다
SHOTS = ROOT / 'build' / 'shots'
SOURCES = devenv.GAMES
LANGS = ['ja', *sorted(p.name.split('.')[0] for p in (ROOT / 'translations').glob('*.header.txt'))]      # 로더가 언어를 늘어놓는 차례
# 시험 도구만 쓰는 위치 (RVA). 로더는 이런 고정 위치를 쓰지 않는다.
# bag: 가방의 기록(60바이트씩, 1번부터), items: 든 물건 수, known: 물건마다 확인되었는지, causes: 겪은 사망 원인의 번호(2바이트씩, 1번부터),
# factors: 칭호마다 얻었는지, cause_page·factor_page: 두 목록에서 보고 있는 쪽
ADDR = {
    '10': dict(read_keys=0x137ce0, get_keys=0x1bdd30, active=0x1a61c0, state=0xcb6e3c, cursor=0xd241ec, puzzles=0xd241c8, puzzle_names=0xcb1830, codepage=0x205a91, connect=0x430228, mci=0x43020c, draw=0x1ae020, naming=0x101cc0, setting=0xcb7727, place=0xc263ac, play=0x18f400, effects=0xc25f40,
               bag=0xc35850, items=0xc194c8, known=0xcd3970, causes=0xcc51c8, cause_page=0xcb6e1c, factors=0xc3a1f0, factor_page=0xcab540),
    '03': dict(read_keys=0x135580, get_keys=0x1bb320, active=0x1a37c0, state=0xcb2958, cursor=0xd1fd34, puzzles=0xd1fd0c, puzzle_names=0xcad034, codepage=0x2030c1, connect=0x42d22c, mci=0x42d210, draw=0x1ab610, naming=0xff930, setting=0xcb3243, place=0xc223ac, play=0x18ca00, effects=0xc21f40,
               bag=0xc31850, items=0xc154c8, known=0xccf488, causes=0xcc0ce8, cause_page=0xcb293c, factors=0xc361f0, factor_page=0xca7064),
    'run': dict(read_keys=0x138780, get_keys=0x1c2440, active=0x1aa8e0, state=0xcbae34, cursor=0xd291e8, puzzles=0xd291c0, puzzle_names=0xcb5828, codepage=0x20a1c1, connect=0x434238, mci=0x43421c, draw=0x1b2730, naming=0x102220, setting=0xcbb71f, place=0xc2a3ac, play=0x193b20, effects=0xc29f40,
                bag=0xc39850, items=0xc1d4c8, known=0xcd7968, causes=0xcc91c0, cause_page=0xcbae14, factors=0xc3e1f0, factor_page=0xcaf53c),
}
ADDR['kr'] = ADDR['10']
KEY = dict(F1=0x3b, F6=0x40, Z=0x2c, X=0x2d, A=0x1e, S=0x1f, C=0x2e, F=0x21, Q=0x10, Y=0x15, ENTER=0x1c, ESC=0x01, SPACE=0x39,
           UP=0xc8, DOWN=0xd0, LEFT=0xcb, RIGHT=0xcd)
VK = dict(F9=0x78, UP=0x26, DOWN=0x28, LEFT=0x25, RIGHT=0x27, ENTER=0x0d, ESC=0x1b, Z=0x5a, X=0x58)
LANG_WINDOW, NAME_WINDOW, DIALOG_WINDOW, BOX = 'DiavoLangWindow', 'DiavoNameWindow', 'DiavoDialogWindow', '#32770'
GAME_SIZE = (400, 300)          # 게임 창은 420x340(F1을 누르면 그 두 배)이다. Windows의 입력 도우미가 띄우는 창은 이보다 작다
EFFECTS = {0: '이동', 0xfc: '오류', 0x1c0: '결정'}      # effects에서의 거리 → 메뉴에서 나는 효과음
MENU, PUZZLES = 9, 13   # 타이틀 메뉴와 「마소년의 문제」가 떠 있을 때의 상태값

k32 = C.WinDLL('kernel32', use_last_error=True)
u32 = C.WinDLL('user32', use_last_error=True)
nt = C.WinDLL('ntdll')
for lib, name, res, args in (
    (k32, 'VirtualAllocEx', C.c_void_p, [W.HANDLE, C.c_void_p, C.c_size_t, W.DWORD, W.DWORD]),
    (k32, 'VirtualProtectEx', W.BOOL, [W.HANDLE, C.c_void_p, C.c_size_t, W.DWORD, C.POINTER(W.DWORD)]),
    (k32, 'WriteProcessMemory', W.BOOL, [W.HANDLE, C.c_void_p, C.c_char_p, C.c_size_t, C.c_void_p]),
    (k32, 'ReadProcessMemory', W.BOOL, [W.HANDLE, C.c_void_p, C.c_void_p, C.c_size_t, C.c_void_p]),
    (k32, 'FlushInstructionCache', W.BOOL, [W.HANDLE, C.c_void_p, C.c_size_t]),
    (u32, 'CreateDesktopW', W.HANDLE, [W.LPCWSTR, W.LPCWSTR, C.c_void_p, W.DWORD, W.DWORD, C.c_void_p]),
    (u32, 'SetThreadDesktop', W.BOOL, [W.HANDLE]),
    (u32, 'GetThreadDesktop', W.HANDLE, [W.DWORD]),
    (u32, 'CloseDesktop', W.BOOL, [W.HANDLE]),
    (u32, 'PostMessageW', W.BOOL, [W.HWND, W.UINT, W.WPARAM, W.LPARAM]),
    (u32, 'GetWindowTextW', C.c_int, [W.HWND, W.LPWSTR, C.c_int]),
    (u32, 'GetClassNameW', C.c_int, [W.HWND, W.LPWSTR, C.c_int]),
    (u32, 'GetDlgItem', W.HWND, [W.HWND, C.c_int]),
    (u32, 'FindWindowExW', W.HWND, [W.HWND, W.HWND, W.LPCWSTR, W.LPCWSTR]),
    (u32, 'SendMessageW', C.c_ssize_t, [W.HWND, W.UINT, W.WPARAM, C.c_void_p]),
    (k32, 'OpenProcess', W.HANDLE, [W.DWORD, W.BOOL, W.DWORD]),
    (k32, 'CloseHandle', W.BOOL, [W.HANDLE]),
    (k32, 'WaitForSingleObject', W.DWORD, [W.HANDLE, W.DWORD]),
    (k32, 'QueryFullProcessImageNameW', W.BOOL, [W.HANDLE, W.DWORD, W.LPWSTR, C.POINTER(W.DWORD)]),
    (k32, 'CreateJobObjectW', W.HANDLE, [C.c_void_p, W.LPCWSTR]),
    (k32, 'SetInformationJobObject', W.BOOL, [W.HANDLE, C.c_int, C.c_void_p, W.DWORD]),
    (k32, 'QueryInformationJobObject', W.BOOL, [W.HANDLE, C.c_int, C.c_void_p, W.DWORD, C.c_void_p]),
    (k32, 'AssignProcessToJobObject', W.BOOL, [W.HANDLE, W.HANDLE]),
    (k32, 'TerminateJobObject', W.BOOL, [W.HANDLE, W.UINT]),
    (nt, 'NtSuspendProcess', C.c_long, [W.HANDLE]),
    (nt, 'NtResumeProcess', C.c_long, [W.HANDLE]),
):
    f = getattr(lib, name); f.restype = res; f.argtypes = args


class STARTUPINFO(C.Structure):
    _fields_ = [('cb', W.DWORD), ('r', W.LPWSTR), ('desktop', W.LPWSTR), ('title', W.LPWSTR), ('x', W.DWORD), ('y', W.DWORD),
                ('xs', W.DWORD), ('ys', W.DWORD), ('xc', W.DWORD), ('yc', W.DWORD), ('fa', W.DWORD), ('flags', W.DWORD),
                ('show', W.WORD), ('cb2', W.WORD), ('r2', C.c_void_p), ('i', W.HANDLE), ('o', W.HANDLE), ('e', W.HANDLE)]


class PROCESS_INFORMATION(C.Structure):
    _fields_ = [('process', W.HANDLE), ('thread', W.HANDLE), ('pid', W.DWORD), ('tid', W.DWORD)]


class JOB_LIMITS(C.Structure):          # JOBOBJECT_EXTENDED_LIMIT_INFORMATION. flags만 쓴다
    _fields_ = [('times', C.c_longlong * 2), ('flags', W.DWORD), ('sizes', C.c_size_t * 2), ('active', W.DWORD), ('affinity', C.c_size_t),
                ('priority', W.DWORD), ('scheduling', W.DWORD), ('io', C.c_ulonglong * 6), ('memory', C.c_size_t * 4)]


class JOB_PROCESSES(C.Structure):       # JOBOBJECT_BASIC_PROCESS_ID_LIST
    _fields_ = [('assigned', W.DWORD), ('count', W.DWORD), ('ids', C.c_size_t * 64)]


USER_DESKTOP = u32.GetThreadDesktop(k32.GetCurrentThreadId())     # 창을 만들지 않고, 돌아올 자리로만 쓴다


def new_job():
    """손잡이가 닫히면 안의 프로세스도 끝나는 작업 개체"""
    job = k32.CreateJobObjectW(None, None); limits = JOB_LIMITS(flags=0x2000)      # KILL_ON_JOB_CLOSE
    if not job or not k32.SetInformationJobObject(job, 9, C.byref(limits), C.sizeof(limits)):
        raise C.WinError(C.get_last_error())
    return job


def image_of(pid):
    h = k32.OpenProcess(0x1000, False, pid)          # QUERY_LIMITED_INFORMATION
    if not h:
        return None
    try:
        name = C.create_unicode_buffer(1024); size = W.DWORD(1024)
        return name.value if k32.QueryFullProcessImageNameW(h, 0, name, C.byref(size)) else None
    finally:
        k32.CloseHandle(h)


def ini_text(path):
    """settings.ini의 글과 그 문자 코드. 로더가 만든 것은 UTF-16이다. 나머지는 바이트를 그대로 돌려놓을 수 있게 latin-1로 푼다"""
    data = path.read_bytes(); code = 'utf-16' if data.startswith(b'\xff\xfe') else 'latin-1'
    return data.decode(code), code


def delete(folder):
    """시험용 복사본을 지운다. 읽기 전용으로 만든 파일도 지우고, 방금 끝난 게임이 놓을 때까지 조금 기다린다"""
    def retry(fn, path, _):
        os.chmod(path, stat.S_IWRITE); fn(path)
    for _ in range(30):
        try:
            if folder.exists():
                shutil.rmtree(folder, onexc=retry)
            return
        except OSError:
            time.sleep(0.1)
    raise OSError(f'시험 폴더를 지우지 못했다: {folder.name}')


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def available(build):
    return (SOURCES[build] / 'diavo.exe').exists()


class Game:
    """복사본 하나와 그것을 실행한 프로세스 하나"""

    def __init__(self, build, slot='a', loader=True, saves=None, prepare=None, folder=None, music=False, first=False):
        """first가 아니면 처음 켤 때의 언어 창이 뜨지 않게 한국어로 정하고 업데이트 확인을 끈 settings.ini를 둔다. first면 배포한 그대로다"""
        self.build, self.addr, self.music, self.loader, self.first = build, ADDR[build], music, loader, first
        base = Path(folder) if folder else Path(tempfile.gettempdir()) / f'diavo-test-{ROOT.name}'
        self.dir = base / f'{build}-{slot}'
        self.exe = self.dir / 'diavo.exe'
        self._fresh_copy(loader, saves)
        if prepare:
            prepare(self.dir)
        self._quiet()
        self.original = {n: sha256(self.dir / n) for n in ('diavo.exe', 'data.dat')}
        self.pi, self.seen, self.job = None, set(), new_job()
        # 게임은 같은 데스크톱에 다른 게임이 떠 있으면 스스로 꺼진다. 그래서 하나에 하나씩 쓴다
        self.desktop_name = f'diavo-{os.getpid()}-{build}-{slot}'
        self.desktop = u32.CreateDesktopW(self.desktop_name, None, None, 0, 0x10000000, None)
        if not self.desktop:
            raise C.WinError(C.get_last_error())

    def _fresh_copy(self, loader, saves):
        delete(self.dir)
        self.dir.mkdir(parents=True)
        src = SOURCES[self.build]
        for n in ('diavo.exe', 'data.dat'):
            shutil.copyfile(src / n, self.dir / n)
        shutil.copytree(src / 'data', self.dir / 'data')
        for s in (saves or {}).items():
            shutil.copyfile(s[1], self.dir / s[0])
        if loader:
            shutil.copytree(DIST, self.dir, dirs_exist_ok=True)

    def _quiet(self):
        """first가 아닌 시험에서는 첫 언어 창이 뜨지 않고 GitHub에 접속하지 않게 한다. prepare나 시험이 정한 것은 그대로 둔다.
        로더를 지웠다가 다시 넣는 시험이 있어 켤 때마다 본다"""
        ini = self.dir / 'diavo_lang' / 'settings.ini'
        if self.first or not self.loader or not ini.parent.is_dir():
            return
        if not ini.exists():
            ini.write_bytes(b'[loader]\r\nlanguage=ko\r\n[update]\r\ncheck=off\r\n')
            return
        text, code = ini_text(ini)
        if re.search(r'(?im)^check[ \t]*=', text):
            return
        head = re.search(r'(?im)^\[update\][ \t\r]*$', text)
        text = text[:head.end()] + '\ncheck=off' + text[head.end():] if head else text + '\r\n[update]\r\ncheck=off\r\n'
        mode = ini.stat().st_mode; os.chmod(ini, stat.S_IWRITE); ini.write_bytes(text.encode(code)); os.chmod(ini, mode)

    # ---- 실행 ----
    def spawn(self, env=None):
        """같은 데스크톱과 작업 개체에서 self.exe를 멈춘 채로 켠다. env는 환경 변수에 더할 것"""
        server.cut_off_all(self.dir)          # 어떤 시험의 로더도 GitHub에 닿지 않게, 프로세스를 켤 때마다 본다
        si = STARTUPINFO(); si.cb = C.sizeof(si); si.desktop = 'WinSta0\\' + self.desktop_name; pi = PROCESS_INFORMATION()
        block = C.create_unicode_buffer(''.join(f'{k}={v}\0' for k, v in {**os.environ, **env}.items())) if env else None
        flags = 0x4 | (0x400 if env else 0)         # CREATE_SUSPENDED, CREATE_UNICODE_ENVIRONMENT
        if not k32.CreateProcessW(str(self.exe), None, None, None, False, flags, block, str(self.exe.parent), C.byref(si), C.byref(pi)):
            raise C.WinError(C.get_last_error())
        if not k32.AssignProcessToJobObject(self.job, pi.process):
            error = C.get_last_error(); k32.TerminateProcess(pi.process, 0); self._release(pi); raise C.WinError(error)
        return pi

    def start(self, patch=None, exe=None, build=None):
        """exe는 게임 폴더 아래의 다른 실행 파일. build는 그것의 빌드"""
        self.exe = self.dir / (exe or 'diavo.exe'); self.addr = ADDR[build or self.build]
        self._quiet()
        self.pi = self.spawn(); self.seen.add(self.pi.pid)
        self._attach()
        if patch:
            patch(self)
        threading.Thread(target=self._mute, daemon=True).start()
        k32.ResumeThread(self.pi.thread)
        self._hush()
        return self

    def follow(self, timeout=SLOW, exe=None, build=None):
        """게임이 스스로 다시 켠 프로세스를 이어서 다룬다. 이 작업 개체에서 처음 보는 번호의 같은 실행 파일이고, 앞의 것은 끝나야 한다"""
        if exe:
            self.exe = self.dir / exe
        if build:
            self.addr = ADDR[build]
        old, end = self.pi, time.time() + timeout

        def another(pid):
            path = image_of(pid)
            return pid not in self.seen and path is not None and os.path.samefile(path, self.exe)
        while not (pid := next((p for p in self._running() if another(p)), None)):
            if time.time() > end:
                raise AssertionError('다시 켜진 게임이 없다')
            time.sleep(0.02)
        handle = k32.OpenProcess(0x1FFFFF, False, pid)
        if not handle:
            raise C.WinError(C.get_last_error())
        self.pi = PROCESS_INFORMATION(handle, None, pid, 0); self.seen.add(pid)
        try:
            nt.NtSuspendProcess(handle)         # 돌고 있는 코드를 고치는 동안 멈춘다
            try:
                self._attach()
            finally:
                nt.NtResumeProcess(handle)
            threading.Thread(target=self._mute, daemon=True).start()
            if old and k32.WaitForSingleObject(old.process, int(max(0, end - time.time()) * 1000)):      # 새것은 그동안 앞의 것을 기다리고 있다
                raise AssertionError('앞의 게임이 끝나지 않는다')
        finally:
            if old:                             # 도중에 실패해도 앞의 것의 손잡이를 남기지 않는다. 프로세스는 close가 끈다
                self._release(old)
        self._hush()
        return self

    def _attach(self):
        self.ring = self.played = 0
        peb = C.c_ulonglong(); nt.NtQueryInformationProcess(self.pi.process, 26, C.byref(peb), 8, None)
        self.base = struct.unpack('<I', self.read_at(peb.value + 8, 4))[0]
        self._install_keys()

    def _hush(self):
        """게임이 음악 함수를 가져오기 표에 받아 적으면 아무것도 하지 않는 것으로 바꾼다. 받아 적기 전의 값은 실행 파일에 있다"""
        if self.music:
            return
        import analyze
        exe = analyze.Exe(self.exe); slot = self.addr['mci']; unset = struct.unpack_from('<I', exe.b, exe.offset(slot))[0]
        if self.wait(lambda: self.u32(slot) != unset, 5, 0.005):
            self.write_at(self.u32(slot), bytes.fromhex('31c0 c21000'))    # mciSendString: xor eax, eax; ret 16

    def _running(self):
        """작업 개체에서 돌고 있는 프로세스의 번호"""
        out = JOB_PROCESSES()
        if not k32.QueryInformationJobObject(self.job, 3, C.byref(out), C.sizeof(out), None):
            raise C.WinError(C.get_last_error())
        return list(out.ids[:out.count])

    def _release(self, pi):
        if pi.thread:
            k32.CloseHandle(pi.thread)
        k32.CloseHandle(pi.process)

    def _install_keys(self):
        """게임이 키를 읽는 호출 하나를 바꿔, 진짜 키에 시험용 키를 더하고 읽은 횟수를 센다.
        시험용 키는 한 바이트에 하나씩이다. 적힌 수만큼 읽는 동안 눌려 있고, 255면 지울 때까지 눌려 있다"""
        a = self.addr; self.inj = k32.VirtualAllocEx(self.pi.process, None, 0x1000, 0x3000, 0x40)
        stub, count = self.inj + 0x200, self.inj + 0x400
        code = (bytes.fromhex('8b442404 50 e8') + struct.pack('<i', self.base + a['get_keys'] - (stub + 10))
                + bytes.fromhex('83c404 56 57 51 8b7c2410 be') + struct.pack('<I', self.inj)
                + bytes.fromhex('b900010000 8a06 84c0 7409 c60701 3cff 7402 fe0e 46 47 49 75ec 59 5f 5e ff05') + struct.pack('<I', count) + bytes.fromhex('31c0 c3'))
        self.write_at(stub, code)
        site = self.base + a['read_keys'] + 0x1b
        assert self.read_at(site, 1) == b'\xe8'
        self.write_at(site + 1, struct.pack('<i', stub - (site + 5)))
        self.write_at(self.base + a['active'], bytes.fromhex('b801000000c3'))   # 창이 앞에 있는 것으로 여기게 한다

    def _mute(self):
        try:
            import comtypes
            from pycaw.pycaw import AudioUtilities
            comtypes.CoInitialize()
            for _ in range(100):               # 소리를 처음 낼 때 생기는 자리 하나만 끄면 된다
                time.sleep(0.2)
                if not self.pi or not self.alive():
                    return
                for s in AudioUtilities.GetAllSessions():
                    if s.ProcessId == self.pi.pid:
                        s.SimpleAudioVolume.SetMute(1, None); return
        except Exception:
            pass   # 소리를 못 꺼도 시험 결과는 같다

    def loudness(self, seconds, meanwhile=None):
        """그동안 잰 소리 크기들 (0~1). 음소거해도 잴 수 있다. comtypes를 부른 스레드는 데스크톱을 옮길 수 없어서 따로 돌린다"""
        out = [0.0]

        def measure():
            import comtypes
            from pycaw.pycaw import AudioUtilities, IAudioMeterInformation
            comtypes.CoInitialize(); end = time.time() + seconds
            while time.time() < end:
                for s in AudioUtilities.GetAllSessions():
                    if s.ProcessId == self.pi.pid:
                        out.append(s._ctl.QueryInterface(IAudioMeterInformation).GetPeakValue())
                time.sleep(0.02)
        t = threading.Thread(target=measure); t.start()
        if meanwhile:
            meanwhile()
        t.join(); return out

    def alive(self):
        return self.exit_code() == 0x103

    def exit_code(self):
        c = W.DWORD(); k32.GetExitCodeProcess(self.pi.process, C.byref(c)); return c.value

    def died(self):
        code = self.exit_code()
        return AssertionError(f'게임이 꺼졌다 ({code:#x})' + (' 백신이 로더를 막았다' if code == 0xC0000906 else ''))

    def close(self):
        """이 복사본에서 켠 게임을 모두 끈다. 게임이 스스로 다시 켠 것도"""
        running = [h for p in self._running() if (h := k32.OpenProcess(0x100000, False, p))]        # SYNCHRONIZE
        try:
            k32.TerminateJobObject(self.job, 0)
            for h in running + ([self.pi.process] if self.pi else []):
                k32.WaitForSingleObject(h, SLOW * 1000)
        finally:
            for h in running:
                k32.CloseHandle(h)
            if self.pi:
                self._release(self.pi); self.pi = None

    def quit(self, timeout=SLOW):
        """창을 닫아 정상으로 끝낸다. 강제로 끄면 게임이 00.dat를 빈 채로 남겨 다음에 키가 먹지 않는다"""
        u32.PostMessageW(self.window(), 0x10, 0, 0)
        return self.ended(timeout)

    def ended(self, timeout=SLOW):
        """게임이 끝나기를 기다려 종료 코드를 돌려준다. 끝나지 않으면 강제로 끄고 None. 게임이 다시 켠 것은 follow가 잇거나 close가 끈다"""
        done = k32.WaitForSingleObject(self.pi.process, int(timeout * 1000)) == 0; code = self.exit_code()
        if not done:
            n = self.frames(); time.sleep(0.3); print(f'     {timeout}초가 지나도 끝나지 않았다. 창 {[w[1] for w in self.windows()]}, 상태 {self.state()}, 장면 {n}→{self.frames()}')
        elif code:
            print(f'     종료 코드 {code:#x}')
        if not done:
            self.close()
            return None
        self._release(self.pi); self.pi = None
        return code

    def remove(self):
        self.close()
        k32.CloseHandle(self.job)
        u32.SetThreadDesktop(USER_DESKTOP); u32.CloseDesktop(self.desktop)
        delete(self.dir)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.remove()

    # ---- 메모리 ----
    def read_at(self, address, n):
        b = C.create_string_buffer(n)
        if not k32.ReadProcessMemory(self.pi.process, address, b, n, None):
            raise C.WinError(C.get_last_error())
        return b.raw

    def write_at(self, address, data):
        old = W.DWORD(); h = self.pi.process
        k32.VirtualProtectEx(h, address, len(data), 0x40, C.byref(old))
        if not k32.WriteProcessMemory(h, address, bytes(data), len(data), None):
            raise C.WinError(C.get_last_error())
        k32.VirtualProtectEx(h, address, len(data), old, C.byref(old)); k32.FlushInstructionCache(h, address, len(data))

    def read(self, rva, n):
        return self.read_at(self.base + rva, n)

    def u32(self, rva):
        return struct.unpack('<I', self.read(rva, 4))[0]

    def state(self):
        return self.u32(self.addr['state'])

    def frames(self):
        """게임이 키를 읽은 횟수. 게임이 움직이는 동안 늘어난다"""
        return struct.unpack('<I', self.read_at(self.inj + 0x400, 4))[0]

    # ---- 창 ----
    def windows(self):
        """창을 다루는 일은 모두 여기를 거친다. 부른 스레드를 이 게임의 데스크톱으로 옮긴다"""
        if not u32.SetThreadDesktop(self.desktop):      # 이대로 두면 게임 창을 찾지 못해 키도 넣지 못한다
            raise C.WinError(C.get_last_error())
        out = []

        @C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
        def cb(h, _):
            p = W.DWORD(); u32.GetWindowThreadProcessId(h, C.byref(p))
            if p.value == self.pi.pid and u32.IsWindowVisible(h):
                cls = C.create_unicode_buffer(100); r = W.RECT()
                # 보는 사이에 사라진 창은 클래스를 읽지 못한다
                if u32.GetClassNameW(h, cls, 100) and u32.GetClientRect(h, C.byref(r)) and r.right * r.bottom:
                    out.append((h, cls.value, r.right * r.bottom))
            return True
        u32.EnumWindows(cb, 0)
        return out

    def window(self, cls=None):
        """게임 창. cls를 주면 그 클래스의 창"""
        def game(w):
            r = W.RECT(); u32.GetClientRect(w[0], C.byref(r))
            return w[1] not in (LANG_WINDOW, NAME_WINDOW, DIALOG_WINDOW, BOX) and r.right >= GAME_SIZE[0] and r.bottom >= GAME_SIZE[1]
        found = [w for w in self.windows() if (w[1] == cls if cls else game(w))]
        return max(found, key=lambda w: w[2])[0] if found else None

    def title(self, cls=None):
        t = C.create_unicode_buffer(300); u32.GetWindowTextW(self.window(cls), t, 300); return t.value

    def shot(self, name=None, cls=None):
        from PIL import ImageGrab
        im = ImageGrab.grab(window=self.window(cls)).convert('RGB')
        if name:
            SHOTS.mkdir(parents=True, exist_ok=True); im.save(SHOTS / f'{name}.png')
        return im

    def notice(self, timeout=10):
        """안내 대화상자의 글. 뜨지 않으면 None"""
        if not self.wait(lambda: self.window(BOX), timeout, 0.05):
            return None
        t = C.create_unicode_buffer(1000); u32.SendMessageW(u32.GetDlgItem(self.window(BOX), 0xFFFF), 0x0D, 1000, t); return t.value

    def dismiss(self):
        u32.PostMessageW(self.window(BOX), 0x10, 0, 0)
        return self.wait(lambda: not self.window(BOX), 3)

    def changed_code(self):
        """실행 파일과 다른 코드의 위치. 시험 도구가 바꾼 곳은 뺀다"""
        import analyze
        exe = analyze.Exe(self.exe); va, size, raw, stored = exe.sections['.text']; size = min(size, stored)
        want = bytearray(exe.b[raw:raw + size]); now = self.read(va, size); move = self.base - exe.base
        for site in exe.relocations():
            if va <= site < va + size - 3:
                struct.pack_into('<I', want, site - va, struct.unpack_from('<I', want, site - va)[0] + move & 0xffffffff)
        ours = {*range(self.addr['read_keys'] + 0x1b, self.addr['read_keys'] + 0x20), *range(self.addr['active'], self.addr['active'] + 6)}
        return [] if now == want else [va + i for i in range(size) if now[i] != want[i] and va + i not in ours]

    # ---- 게임 함수 부르기 ----
    def call(self, rva, word, value):
        """주 스레드가 다음에 키를 읽을 때, word에 2바이트 값을 적고 바로 이어서 인자 없는 게임 함수 하나를 한 번 부르게 한다.
        값을 밖에서 미리 적으면 부르기 전에 게임이 다시 적어 버릴 때가 있다"""
        room, flag, stub = self.inj + 0x600, self.inj + 0x6f0, self.inj + 0x200; first = self.read_at(stub, 5)
        if first[0] != 0xe9:
            rel = lambda to, at: struct.pack('<i', to - (at + 4))
            code = b'\x83\x3d' + struct.pack('<I', flag) + b'\x00\x74\x1d\xc7\x05' + struct.pack('<II', flag, 0) + b'\x60'          # cmp [flag], 0; je; mov [flag], 0; pushad
            code += b'\x66\xa1' + struct.pack('<I', flag + 4) + b'\x66\xa3' + struct.pack('<I', self.base + word) + b'\xe8'       # mov ax, [flag + 4]; mov [word], ax; call
            code += rel(self.base + rva, room + len(code)) + b'\x61' + first + b'\xe9'
            self.write_at(room, code + rel(stub + 5, room + len(code))); self.write_at(stub, b'\xe9' + rel(room, stub + 1))
        self.write_at(flag + 4, struct.pack('<H', value)); self.write_at(flag, b'\1\0\0\0')

    # ---- 화면에 그리는 글 ----
    def texts(self, seconds=0.3, meanwhile=None):
        """그동안 화면에 그린 글을 차례대로. (x, y, 색, 글꼴 번호, 글) 하나에 한 번씩. 로더가 준비를 마친 뒤에만 부른다"""
        import codes
        if not self.ring:
            self._install_recorder()
        self.write_at(self.ring - 4, bytes(4))
        if meanwhile:
            meanwhile()
        n = self.frames(); time.sleep(seconds); self.wait(lambda: self.frames() > n + 1, 2, 0.01)   # PC가 바쁘면 그동안 한 장면도 다 그리지 못한다
        count = min(struct.unpack('<I', self.read_at(self.ring - 4, 4))[0], 4096); data = self.read_at(self.ring, count * 128); out = {}
        for i in range(0, len(data), 128):
            x, y, colour, font = struct.unpack_from('<iiIi', data, i); raw = data[i + 16:i + 128].split(b'\0')[0]
            try:
                out[x, y, colour, font, codes.decode(raw)] = 1
            except (UnicodeDecodeError, IndexError):
                out[x, y, colour, font, raw.decode('cp932', 'replace')] = 1
        return list(out)

    def _install_recorder(self):
        """DxLib의 DrawStringToHandle이 첫 세 명령을 마친 자리에 끼어들어 넘어온 값을 적는다. 로더가 바꾼 뒤의 글이 온다"""
        room = k32.VirtualAllocEx(self.pi.process, None, 0x81000, 0x3000, 0x40); index, self.ring = room + 0xffc, room + 0x1000
        site = self.base + self.addr['draw'] + 9; first = self.read_at(site, 5); assert first[0] == 0xa1
        p = lambda v: struct.pack('<I', v)
        code = (b'\x60\xa1' + p(index) + b'\xff\x05' + p(index) + bytes.fromhex('25ff0f0000 c1e007 05') + p(self.ring)
                + bytes.fromhex('8bf8 8b4508ab 8b450cab 8b4514ab 8b4518ab 8b7510 b96f000000 85f6 7408 ac aa 84c0 7402 e2f8 c60700 61') + first)
        self.write_at(room, code + b'\xe9' + struct.pack('<i', site + 5 - (room + len(code) + 5)))
        self.write_at(site, b'\xe9' + struct.pack('<i', room - (site + 5)))

    # ---- 효과음 ----
    def effects(self, meanwhile, seconds=0.2):
        """그동안 게임이 낸 효과음의 이름을 차례로. 소리의 크기를 재는 것과 달리 PC가 바빠도 틀리지 않는다"""
        if not self.played:
            self._record_effects()
        self.write_at(self.played, bytes(4)); meanwhile(); time.sleep(seconds)
        count = struct.unpack('<I', self.read_at(self.played, 4))[0]; names = {self.u32(self.addr['effects'] + k): v for k, v in EFFECTS.items()}
        return [names.get(n, '다른 소리') for n in struct.unpack(f'<{count}I', self.read_at(self.played + 4, 4 * count))]

    def _record_effects(self):
        """DxLib의 PlaySoundMem이 맨 처음 부르는 함수 앞에 끼어들어 넘어온 소리 번호를 적는다"""
        room = k32.VirtualAllocEx(self.pi.process, None, 0x2000, 0x3000, 0x40); self.played = room + 0x1000
        site = self.base + self.addr['play'] + 3; kind, distance = struct.unpack('<Bi', self.read_at(site, 5)); assert kind == 0xe8
        p = lambda v: struct.pack('<I', v)
        code = (b'\x50\x51\xa1' + p(self.played) + b'\xff\x05' + p(self.played) + bytes.fromhex('25ff000000 8b4d08 890c85') + p(self.played + 4)
                + b'\x59\x58\xe9')
        self.write_at(room, code + struct.pack('<i', site + 5 + distance - (room + len(code) + 4)))
        self.write_at(site + 1, struct.pack('<i', room - (site + 5)))

    # ---- 조작 ----
    def tap(self, *names, hold=0.06, gap=0.25, sure=True):
        """키를 차례로 누른다. 게임이 딱 한 번 읽는 동안만 눌러서, PC가 바빠도 놓치거나 두 번 먹히지 않는다.
        게임이 누른 것을 읽으면 뗀 것을 읽는 차례까지 지난 뒤에 다음으로 간다. 누른 것을 처리하는 장면이 길 때 곧바로 다시 누르면
        두 장면이 이어서 눌린 것으로 보여 게임이 둘째를 모른다.
        길게 누를 때와 sure를 끌 때는 hold초 동안 누른다. 대사가 나오는 동안에는 게임이 키를 드문드문 읽으므로, 거듭 누르는 곳에서는 sure를 끈다"""
        for n in names:
            key = self.inj + KEY[n]; once = sure and hold < 0.3; end = time.time() + 1
            self.write_at(key, b'\1' if once else b'\xff'); time.sleep(hold)
            while once and time.time() < end and self.alive() and self.read_at(key, 1) != b'\0':
                time.sleep(0.005)
            if once and self.alive() and self.read_at(key, 1) == b'\0':
                # 읽은 그 차례가 아직 세어지지 않았을 수 있어 둘을 기다린다. 창이 떠서 게임이 더 읽지 않으면 3초에 그만둔다
                seen, end = self.frames(), time.time() + 3
                while time.time() < end and self.alive() and self.frames() < seen + 2:
                    time.sleep(0.005)
            if self.alive():
                self.write_at(key, b'\0')
            time.sleep(gap)

    def post_key(self, vk, cls=None, repeat=False):
        h = self.window(cls)
        u32.PostMessageW(h, 0x100, vk, 0x40000001 if repeat else 1)
        if not repeat:
            u32.PostMessageW(h, 0x101, vk, 0xC0000001 - (1 << 32))

    def open_window(self):
        """F9로 언어 창을 연다"""
        self.post_key(VK['F9'])
        return self.wait(lambda: self.window(LANG_WINDOW), 3, 0.02)

    def press(self, *names):
        """언어 창에 키를 넣는다"""
        for n in names:
            if self.window(LANG_WINDOW):
                self.post_key(VK[n], LANG_WINDOW); time.sleep(0.08)

    def row(self, lang=None):
        """언어 창에서 그 언어(주지 않으면 지금 언어)의 줄. 일본어가 마지막 언어이고, 그 아래가 글꼴, 효과음 글자, 업데이트 확인, 지금 확인이다"""
        return (LANGS.index(lang or re.findall(r'language: (\w+)', self.log())[-1]) - 1) % len(LANGS)

    def speak(self, lang):
        """언어 창에서 그 언어를 고른다"""
        down = self.row(lang) - self.row(); self.open_window()
        self.press(*['DOWN' if down > 0 else 'UP'] * abs(down), 'ENTER'); return self.closed()

    def toggle_effects(self):
        """언어 창의 효과음 글자 줄(아래에서 셋째)에서 바꾼다. 효과음을 옮긴 언어일 때만 쓴다"""
        self.open_window(); self.press(*['DOWN'] * (len(LANGS) + 1 - self.row()), 'RIGHT', 'ESC'); return self.closed()

    def window_size(self):
        """F1로 창 크기를 바꾼다. 작은 창과 큰 창뿐이라 두 번 부르면 처음으로 돌아온다"""
        size = lambda: [w[2] for w in self.windows()]; before = size(); self.tap('F1'); return self.wait(lambda: size() != before, 5, 0.02)

    def closed(self, timeout=3):
        """언어 창이 닫히고 게임이 다시 움직이기 시작할 때까지"""
        gone = self.wait(lambda: not self.window(LANG_WINDOW), timeout, 0.02); n = self.frames()
        return gone and self.wait(lambda: self.frames() > n + 1, timeout, 0.02)

    def log(self):
        return (self.dir / 'diavo_lang' / 'log.txt').read_text(encoding='utf-8')

    def wait(self, cond, timeout=10, step=0.05):
        t = time.time()
        while time.time() - t < timeout:
            if not self.alive():
                raise self.died()
            if cond():
                return True
            time.sleep(step)
        return False

    def wait_menu(self, timeout=40):
        """타이틀 메뉴까지 넘긴다"""
        t = time.time()
        while time.time() - t < timeout:
            if not self.alive():
                raise self.died()
            if self.window() and self.state() == MENU:
                time.sleep(0.5); return self
            if self.window() and self.state() < MENU - 2:   # 로고와 타이틀. 그 뒤는 저절로 메뉴까지 간다
                self.tap('Z', gap=0.3)
            else:                                           # 여기서 더 누르면 메뉴의 첫 줄을 고르게 된다
                time.sleep(0.05)
        raise AssertionError(f'메뉴에 가지 못했다 (상태 {self.state()})')

    def choose(self, row):
        """타이틀 메뉴에서 row번째 줄을 고른다"""
        for _ in range(12):
            if self.u32(self.addr['cursor']) == row:
                break
            self.tap('DOWN', gap=0.15)
        self.tap('Z')

    def playing(self):
        """조작할 수 있는 때인지. 그때는 오른쪽에 장비 칸이 나와 있다"""
        im = self.shot(); s = im.width // 420; r, _, b = im.getpixel((352 * s, 90 * s))
        return b > 120 > r

    def begin(self, timeout=45):
        """메뉴에서 모험을 시작해 조작할 수 있는 곳까지 간다. 저장 파일이 있으면 이어 하고, 없으면 도입부를 넘겨 집까지 간다"""
        self.choose(0); time.sleep(0.8); return self.skip(timeout)

    def skip(self, timeout=45):
        """대사를 넘겨 조작할 수 있는 곳까지 간다"""
        t = time.time()
        while not self.playing():
            if time.time() - t > timeout:
                raise AssertionError('조작할 수 있는 곳까지 가지 못했다')
            self.tap('Z', hold=0.04, gap=0.06, sure=False)
        time.sleep(0.5); return self

    def open_settings(self, row=None):
        """게임 메뉴 → 설정 → 시스템. row를 주면 커서를 그 줄로 옮긴다. 막 들어선 곳에서는 게임이 메뉴 키를 흘릴 때가 있어, 열릴 때까지 다시 한다"""
        for _ in range(5):
            self.tap('A', gap=0.4); self.tap('RIGHT', 'DOWN', 'Z', 'UP', 'UP', 'Z')
            if any((x, y) == (145, 90) for x, y, *_ in self.texts(0.2)):      # 첫 줄 「게임 속도」
                break
            self.tap('X', 'X', 'X')
        else:
            raise AssertionError('설정 화면이 열리지 않는다')
        for _ in range(10):
            if row in (None, self.read(self.addr['setting'], 1)[0]):
                break
            self.tap('DOWN', gap=0.12)
        if row not in (None, self.read(self.addr['setting'], 1)[0]):
            raise AssertionError(f'설정 화면의 {row}번째 줄로 가지 못한다 (지금 {self.read(self.addr["setting"], 1)[0]})')
        time.sleep(0.2)

    def offline(self):
        """통신 모드가 켜져도 서버에 접속하지 못하게 한다. 이 프로세스 안의 connect만 바꾼다"""
        self.write_at(self.u32(self.addr['connect']), bytes.fromhex('83c8ff c20c00'))   # or eax, -1; ret 12

    def untouched(self):
        """원본 파일이 그대로인지"""
        return all(sha256(self.dir / n) == h for n, h in self.original.items())


def japanese_codepage(g):
    """로더 없이 문자 코드만 932로 고정한다. start(patch=…)에 넘긴다"""
    site = g.base + g.addr['codepage']; room = g.inj + 0x700        # DxLib이 찾은 GetOEMCP의 주소를 적어 두는 명령
    kind, slot = struct.unpack('<BI', g.read_at(site, 5)); assert kind == 0xA3
    g.write_at(room, bytes.fromhex('b8a4030000c3'))                 # mov eax, 932; ret
    g.write_at(room + 16, b'\xc7\x05' + struct.pack('<II', slot, room) + b'\xe9' + struct.pack('<i', site + 5 - (room + 31)))
    g.write_at(site, b'\xe9' + struct.pack('<i', room + 16 - (site + 5)))


def white(im, box):
    """그 안에서 흰 글자가 차지한 자리"""
    return [p > 235 for p in im.crop(box).convert('L').tobytes()]


def japanese(texts):
    """그 가운데 일본어 글자가 든 글"""
    return [t for t in texts if re.search('[\u3041-\u30fa\u4e00-\u9fff\uff66-\uff9d]', t)]


def parallel(fn, items, at_once=4):
    """게임 여러 개를 한꺼번에 돌린다"""
    with ThreadPoolExecutor(at_once) as pool:
        return list(pool.map(fn, items))


class Check:
    """assert 대신 모두 돌려 보고 끝에 정리한다"""
    def __init__(self):
        self.bad = 0

    def __call__(self, ok, text):
        print(('ok   ' if ok else 'FAIL ') + text); self.bad += not ok; return ok

    def done(self):
        print('모두 통과' if not self.bad else f'{self.bad}개 실패'); sys.exit(1 if self.bad else 0)
