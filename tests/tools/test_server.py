"""게임 시험의 로더는 진짜 GitHub에 닿지 않아야 한다. 복사한 winmm.dll의 주소를 바꾸는 것(tests/ingame/server.py)"""
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

import common

sys.path.insert(0, str(common.ROOT / 'tests' / 'ingame'))
import harness
import server

DLL = common.ROOT / 'build' / 'dist' / 'winmm.dll'
GITHUB = 'github.com'.encode('utf-16-le')


class CutOff(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory(); self.addCleanup(folder.cleanup); self.dir = Path(folder.name)
        (self.dir / 'versions' / 'x').mkdir(parents=True)
        for to in (self.dir / 'winmm.dll', self.dir / 'versions' / 'x' / 'winmm.dll'):
            shutil.copyfile(DLL, to)

    def test_every_loader_in_the_folder_is_cut_off(self):
        server.cut_off_all(self.dir)
        for dll in (self.dir / 'winmm.dll', self.dir / 'versions' / 'x' / 'winmm.dll'):
            data = dll.read_bytes()
            self.assertNotIn(GITHUB, data)
            self.assertEqual(server.source(data)[:3], ('127.0.0.1', 1, 0))
        self.assertIn(GITHUB, DLL.read_bytes(), 'build/dist는 건드리지 않는다')

    def test_starting_a_process_cuts_off_first(self):
        """어떤 시험이든 프로세스를 켤 때에는 이미 바뀌어 있다"""
        g = harness.Game.__new__(harness.Game)
        g.dir, g.exe, g.desktop_name, g.job = self.dir, Path(sys.executable), 'Default', harness.new_job()
        self.addCleanup(harness.k32.CloseHandle, g.job); self.addCleanup(harness.k32.TerminateJobObject, g.job, 0)
        pi = g.spawn()                      # 멈춘 채로 켠 것이라 아무것도 하지 않고 작업 개체와 함께 끝난다
        self.addCleanup(g._release, pi)
        self.assertNotIn(GITHUB, (self.dir / 'winmm.dll').read_bytes())

    def test_a_server_address_replaces_the_refusing_one_and_stays(self):
        dll, key = self.dir / 'winmm.dll', bytes(range(64))
        server.cut_off_all(self.dir)
        dll.write_bytes(server.patched(dll.read_bytes(), '127.0.0.1', 4321, 0, key, '/r/'))
        server.cut_off_all(self.dir)
        self.assertEqual(server.source(dll.read_bytes()), ('127.0.0.1', 4321, 0, key, '/r/'))

    def test_stops_when_the_address_is_not_found_exactly_once(self):
        data = DLL.read_bytes(); at = server.locate(data)
        for bad in (data + data[at:at + server.SIZE], data[:at] + bytes(server.SIZE) + data[at + server.SIZE:]):
            (self.dir / 'winmm.dll').write_bytes(bad)
            with self.assertRaises(AssertionError):
                server.cut_off_all(self.dir)

    def test_leaves_other_peoples_dll_alone(self):
        (self.dir / 'winmm.dll').write_bytes(b'MZ somebody else')
        server.cut_off_all(self.dir)
        self.assertEqual((self.dir / 'winmm.dll').read_bytes(), b'MZ somebody else')


if __name__ == '__main__':
    unittest.main()
