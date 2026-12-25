"""게임 시험의 도구(tests/ingame/harness.py) 가운데 게임 없이 볼 수 있는 것"""
import ctypes as C
import ctypes.wintypes as W
import sys
import tempfile
import unittest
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
        g.exe, g.addr, g.desktop_name, g.job, g.pi, g.seen = Path(sys.executable), harness.ADDR['10'], 'Default', harness.new_job(), None, set()
        self.addCleanup(harness.k32.CloseHandle, g.job); self.addCleanup(harness.k32.TerminateJobObject, g.job, 0)
        old = g.pi = g.spawn(); g.seen.add(old.pid); g.spawn()
        with self.assertRaises(OSError):
            g.follow(timeout=10)
        flags = W.DWORD()
        self.assertFalse(C.windll.kernel32.GetHandleInformation(W.HANDLE(old.process), C.byref(flags)))
        g._release(g.pi); g.pi = None
