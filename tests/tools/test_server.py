"""게임 시험의 로더는 진짜 GitHub에 닿지 않아야 한다. 복사한 winmm.dll의 주소를 바꾸는 것(tests/ingame/server.py)"""
import io
import shutil
import sys
import tempfile
import unittest
import urllib.request
import zipfile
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


class Releases(unittest.TestCase):
    """새 판을 만들고 게임 폴더를 시험 서버로 돌리는 것"""
    def setUp(self):
        folder = tempfile.TemporaryDirectory(); self.addCleanup(folder.cleanup); self.dir = Path(folder.name)
        self.server = server.Server(self.dir / 'server'); self.addCleanup(self.server.close)
        self.game = self.dir / 'game'; (self.game / 'diavo_lang').mkdir(parents=True); shutil.copyfile(DLL, self.game / 'winmm.dll')

    def get(self, path):
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        return opener.open(f'http://127.0.0.1:{self.server.port}{path}', timeout=10).read()

    def test_the_new_loader_points_back_at_this_server(self):
        # 업데이트를 깐 게임은 하네스가 손대기 전에 새 DLL을 올린다. 그 DLL이 GitHub를 가리키면 시험이 밖으로 나간다
        with zipfile.ZipFile(io.BytesIO(self.server.package)) as z:
            dll = z.read('winmm.dll')
        self.assertEqual(server.source(dll)[:3], ('127.0.0.1', self.server.port, 0))
        self.assertNotIn(GITHUB, dll); self.assertNotEqual(dll, DLL.read_bytes())

    def test_point_turns_the_check_on_against_this_server_only(self):
        self.server.point(self.game, 'en')
        self.assertEqual(server.source((self.game / 'winmm.dll').read_bytes())[:4], ('127.0.0.1', self.server.port, 0, self.server.key))
        self.assertEqual((self.game / 'diavo_lang' / 'settings.ini').read_bytes(), b'[loader]\r\nlanguage=en\r\n[update]\r\ncheck=on\r\n')

    def test_point_fails_when_there_is_no_loader(self):
        (self.game / 'winmm.dll').unlink()
        with self.assertRaises(AssertionError):
            self.server.point(self.game)

    def test_answers_with_the_release_and_writes_down_each_request(self):
        zip_path = f'/releases/download/{self.server.version}/{self.server.name}'
        self.assertEqual(self.get('/releases/latest/download/update.txt'), self.server.update)
        self.assertEqual(self.get(zip_path), self.server.package)
        self.assertEqual(self.server.requests, ['/releases/latest/download/update.txt', zip_path])

if __name__ == '__main__':
    unittest.main()
