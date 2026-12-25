import hashlib
import os
import re
import subprocess
import tempfile
import unittest
import zipfile
from pathlib import Path

import common
import package
from common import row
from devenv import BUILD

FILES = {'winmm.dll', 'diavo_lang/ko.txt', 'diavo_lang/en.txt', 'diavo_lang/ko.pic', 'diavo_lang/en.pic',
         'diavo_lang/hangul.otf', 'diavo_lang/NanumSquareB.ttf', 'diavo_lang/GmarketSansTTFMedium.ttf',
         'diavo_lang/README.txt', 'diavo_lang/README-en.txt', 'diavo_lang/LICENSE-font.txt', 'diavo_lang/LICENSE-MinHook.txt'}
READMES = {'README.txt': ('F9', '원본', '01.dat', 'winmm.dll', 'ko.txt', 'log.txt', '問題', '통신'),
           'README-en.txt': ('F9', 'original', '01.dat', 'winmm.dll', 'en.txt', 'log.txt', '問題', 'Network')}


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

    def test_readmes_are_filled_in_and_open_in_notepad(self):
        for name, words in READMES.items():
            with self.subTest(name):
                with zipfile.ZipFile(self.zip) as z:
                    raw = z.read(f'diavo_lang/{name}')
                text = raw.decode('utf-8-sig')
                self.assertTrue(raw.startswith(b'\xef\xbb\xbf') and text.count('\n') == text.count('\r\n'))
                self.assertNotIn('{', text)
                self.assertIn(self.zip.stem.split('-')[-1], text)
                self.assertEqual([w for w in words if w not in text], [])

    def test_every_language_has_the_same_version_and_labels(self):
        """F9 창과 안내문에 버전이 하나로 나온다. 빠진 문구는 로더가 영어로 채우므로, 한국어 파일에서 빠지면 영어가 섞인다"""
        labels = {}
        for lang in ('ko', 'en'):
            with zipfile.ZipFile(self.zip) as z:
                text = z.read(f'diavo_lang/{lang}.txt').decode('utf-8-sig')
            labels[lang] = dict(re.findall(r'^# (\w+): ([^\r\n]+)', text, re.M))
            self.assertEqual((labels[lang]['language'], labels[lang]['version']), (lang, self.zip.stem.split('-')[-1]))
        fitting = {'font', 'size', 'width', 'shift'}              # 글꼴 맞추기. 게임의 글꼴로 나오는 언어에는 없다
        self.assertEqual(set(labels['ko']) - fitting, set(labels['en']) - fitting)

    def test_fonts_a_player_can_choose_are_in_the_package(self):
        with zipfile.ZipFile(self.zip) as z:
            fonts = re.findall(r'^# font: (\S+) \| ([^\r\n]+)', z.read('diavo_lang/ko.txt').decode('utf-8-sig'), re.M)
        self.assertEqual([name for _, name in fonts], ['본고딕', '나눔스퀘어', 'G마켓 산스'])
        self.assertEqual({f'diavo_lang/{file}' for file, _ in fonts}, {f for f in FILES if f.endswith(('.otf', '.ttf'))})

    def test_the_loader_can_unpack_it(self):
        """게임 안 업데이트가 이 파일을 푼다"""
        out = subprocess.run([str(BUILD / 'tests' / 'test_zip.exe')], env={**os.environ, 'DIAVO_ZIP': str(self.zip)}, capture_output=True, text=True, encoding='utf-8')
        with zipfile.ZipFile(self.zip) as z:
            files = z.infolist()
        self.assertEqual((out.returncode, re.findall(r'package: (\d+) files, (\d+) bytes', out.stdout)), (0, [(str(len(files)), str(sum(f.file_size for f in files)))]))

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
