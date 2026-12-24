import hashlib
import tempfile
import unittest
import zipfile
from pathlib import Path

import common
import package
from common import row

FILES = {'winmm.dll', 'diavo_lang/ko.txt', 'diavo_lang/hangul.otf', 'diavo_lang/README.txt', 'diavo_lang/LICENSE-font.txt', 'diavo_lang/LICENSE-MinHook.txt'}


class Package(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder = tempfile.TemporaryDirectory(); cls.addClassCleanup(folder.cleanup); cls.folder = Path(folder.name)       # build에 만들면 내보낸 묶음을 덮어쓴다
        cls.zip = package.make(scan=False, folder=cls.folder)          # 백신 검사는 배포할 때 하고, 시험은 test_scan이 따로 본다

    def test_has_exactly_the_files_a_player_needs(self):
        with zipfile.ZipFile(self.zip) as z:
            self.assertEqual(set(z.namelist()), FILES)          # 게임 본체(diavo.exe, data.dat)는 넣지 않는다

    def test_is_named_after_the_translation(self):
        self.assertRegex(self.zip.name, r'^diavolo-multilang-2026\.\d+\.\d+\.zip$')

    def test_readme_is_filled_in_and_opens_in_notepad(self):
        with zipfile.ZipFile(self.zip) as z:
            raw = z.read('diavo_lang/README.txt')
        text = raw.decode('utf-8-sig')
        self.assertTrue(raw.startswith(b'\xef\xbb\xbf') and text.count('\n') == text.count('\r\n'))
        self.assertNotIn('{', text)
        self.assertIn(self.zip.stem.split('-')[-1], text)
        for word in ('F9', '원본', '01.dat', 'winmm.dll', 'ko.txt', 'log.txt', '問題', '통신'):
            self.assertIn(word, text)

    def test_same_sources_give_the_same_file(self):
        first = hashlib.sha256(self.zip.read_bytes()).hexdigest()
        self.assertEqual(hashlib.sha256(package.make(scan=False, folder=self.folder).read_bytes()).hexdigest(), first)

    def test_stops_when_the_table_has_errors(self):
        with self.assertRaises(SystemExit) as stop:
            package.make([row('持ち物', '가지고 있는 물건 전부', limit=5)], scan=False, folder=self.folder)
        self.assertIn('too-long', str(stop.exception))


class Scan(unittest.TestCase):
    def test_reads_what_defender_says(self):
        found = 'Scan starting...\n<==LIST==>\nThreat                  : Trojan:Win32/Wacatac.H!ml\nResources               : 1 total\n'
        self.assertEqual(package.threats(found), ['Trojan:Win32/Wacatac.H!ml'])
        self.assertEqual(package.threats('Scan starting...\nScan finished.\nScanning x found no threats.\n'), [])


if __name__ == '__main__':
    unittest.main()
