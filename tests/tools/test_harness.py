"""게임 시험의 도구(tests/ingame/harness.py) 가운데 게임 없이 볼 수 있는 것"""
import ctypes as C
import ctypes.wintypes as W
import os
import struct
import sys
import tempfile
import threading
import time
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import common

sys.path.insert(0, str(common.ROOT / 'tests' / 'ingame'))
import harness


def told(ini, section, key):
    """Windows가 읽는 값"""
    out = C.create_unicode_buffer(64); C.windll.kernel32.GetPrivateProfileStringW(section, key, '', out, 64, str(ini)); return out.value


class Quiet(unittest.TestCase):
    """로더가 만든 settings.ini는 UTF-16이다. 거기에 ASCII를 덧붙이면 업데이트 확인이 켜진 채로 게임이 뜬다"""

    def quiet(self, data):
        folder = tempfile.TemporaryDirectory(); self.addCleanup(folder.cleanup)
        g = harness.Game.__new__(harness.Game); g.dir, g.first, g.loader = Path(folder.name), False, True
        ini = g.dir / 'diavo_lang' / 'settings.ini'; ini.parent.mkdir(); ini.write_bytes(data)
        g._quiet()
        return ini

    def test_turns_the_check_off_in_a_unicode_file(self):
        for text in ('[loader]\r\nlanguage=Tiếng Việt\r\n', '[update]\r\nx=1\r\n[loader]\r\nlanguage=Tiếng Việt\r\n'):
            ini = self.quiet(text.encode('utf-16'))
            self.assertEqual((told(ini, 'update', 'check'), told(ini, 'loader', 'language')), ('off', 'Tiếng Việt'))
            self.assertEqual(ini.read_bytes()[:2], b'\xff\xfe')

    def test_leaves_what_a_test_has_set(self):
        for data in ('[update]\r\ncheck=on\r\n'.encode('utf-16'), b'[update]\r\ncheck=on\r\n'):
            self.assertEqual(self.quiet(data).read_bytes(), data)

    def test_keeps_the_bytes_of_an_ansi_file(self):
        data = '[loader]\r\nlanguage=한국어\r\n'.encode('cp949')
        self.assertTrue(self.quiet(data).read_bytes().startswith(data))


class Follow(unittest.TestCase):
    """새 프로세스를 잇다가 실패해도 앞의 것의 손잡이가 남지 않는다. 멈춘 채로 켠 실제 프로세스 둘을 쓴다. 게임이 아니라서 잇기가 실패한다"""

    def test_releases_the_old_process_when_it_fails(self):
        g = harness.Game.__new__(harness.Game)
        empty = tempfile.TemporaryDirectory(); self.addCleanup(empty.cleanup)
        g.dir, g.exe, g.addr, g.desktop_name, g.job, g.pi, g.seen = Path(empty.name), Path(sys.executable), harness.ADDR['10'], 'Default', harness.new_job(), None, set()
        self.addCleanup(harness.k32.CloseHandle, g.job); self.addCleanup(harness.k32.TerminateJobObject, g.job, 0)
        old = g.pi = g.spawn(); g.seen.add(old.pid); g.spawn()
        with self.assertRaises(OSError):
            g.follow(timeout=10)
        flags = W.DWORD()
        self.assertFalse(C.windll.kernel32.GetHandleInformation(W.HANDLE(old.process), C.byref(flags)))
        g._release(g.pi); g.pi = None


class Windows(unittest.TestCase):
    """게임 창은 실제 크기가 있는 창이다. Windows의 입력 도우미 창은 크기가 없거나 작다. 보이지 않는 데스크톱의 진짜 창으로 본다"""

    def test_takes_only_a_window_of_a_real_size_for_the_games(self):
        u32 = C.WinDLL('user32'); create = u32.CreateWindowExW; create.restype = W.HWND
        create.argtypes = [W.DWORD, W.LPCWSTR, W.LPCWSTR, W.DWORD, C.c_int, C.c_int, C.c_int, C.c_int, W.HWND, W.HMENU, W.HINSTANCE, C.c_void_p]
        u32.DestroyWindow.argtypes = [W.HWND]
        g = harness.Game.__new__(harness.Game); g.pi = harness.PROCESS_INFORMATION(None, None, os.getpid(), 0)
        g.desktop = harness.u32.CreateDesktopW(f'diavo-windows-{os.getpid()}', None, None, 0, 0x10000000, None)
        self.addCleanup(harness.u32.CloseDesktop, g.desktop)

        def shown(*sizes):
            """sizes의 창을 한 스레드가 만들어 둔 동안 다른 스레드가 본다. 창이 있는 스레드는 데스크톱을 다시 고를 수 없다"""
            made, ready, done = [], threading.Event(), threading.Event()

            def own():
                harness.u32.SetThreadDesktop(g.desktop)
                made.extend(create(0, 'STATIC', 'x', 0x90000000, 0, 0, w, h, None, None, None, None) for w, h in sizes)    # WS_POPUP | WS_VISIBLE
                ready.set(); done.wait()
                for w in made:
                    u32.DestroyWindow(w)
            owner = threading.Thread(target=own); owner.start(); ready.wait()
            try:
                with ThreadPoolExecutor(1) as pool:
                    return made, pool.submit(lambda: (g.window(), [w[0] for w in g.windows()], g.window('Static'))).result()
            finally:
                done.set(); owner.join()
        made, (game, listed, static) = shown((0, 0), (200, 200))
        self.assertEqual((game, listed, static), (None, [made[1]], made[1]))
        made, (game, _, _) = shown((420, 340))
        self.assertEqual(game, made[0])


class Tap(unittest.TestCase):
    """게임이 누른 것을 처리하느라 오래 걸려도, 다음에 누르기 전에 뗀 것을 읽게 한다. 게임 대신, 넣어 둔 코드가 하는 일을 하는 스레드를 쓴다"""

    def test_every_press_is_seen_as_one(self):
        g = harness.Game.__new__(harness.Game); memory = (C.c_ubyte * 0x1000)(); g.inj = C.addressof(memory)
        g.pi = harness.PROCESS_INFORMATION(harness.k32.OpenProcess(0x1FFFFF, False, os.getpid()), None, os.getpid(), 0)
        self.addCleanup(harness.k32.CloseHandle, g.pi.process)
        key, stop, presses = harness.KEY['Z'], threading.Event(), []

        def game():
            held = 0
            while not stop.is_set():
                raw = memory[key]                               # 읽기: 255가 아니면 하나 줄이고, 읽은 횟수를 센다
                if raw and raw != 255:
                    memory[key] = raw - 1
                struct.pack_into('<I', memory, 0x400, struct.unpack_from('<I', memory, 0x400)[0] + 1)
                held = held + 1 if raw else 0
                if held == 1:                                   # 새로 눌린 것만 안다. 첫 번째의 일은 오래 걸린다
                    presses.append(time.time())
                    if len(presses) == 1:
                        time.sleep(0.6)
                time.sleep(1 / 60)
        thread = threading.Thread(target=game); thread.start()
        try:
            g.tap('Z', 'Z', 'Z', gap=0.15); time.sleep(0.1)
        finally:
            stop.set(); thread.join()
        self.assertEqual(len(presses), 3)


class Settings(unittest.TestCase):
    """설정 화면이 열리지 않았거나 그 줄에 가지 못했으면 그 자리에서 알린다. 게임이 하는 대답만 바꿔 넣는다"""

    def test_says_when_the_screen_or_the_row_is_not_reached(self):
        g = harness.Game.__new__(harness.Game); g.addr = {'setting': 0}
        g.tap, g.texts, g.read = (lambda *a, **k: None), (lambda *a, **k: []), (lambda *a: bytes([0]))
        for row in (None, 7):
            with self.assertRaisesRegex(AssertionError, '설정 화면이 열리지'):
                g.open_settings(row)
        g.texts = lambda *a, **k: [(145, 90, 0, 0, '게임 속도')]
        with self.assertRaisesRegex(AssertionError, '7번째 줄'):
            g.open_settings(7)
        g.read = lambda *a: bytes([7])
        g.open_settings(7); g.open_settings()
