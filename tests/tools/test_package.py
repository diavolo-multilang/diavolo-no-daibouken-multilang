import contextlib
import hashlib
import io
import os
import re
import subprocess
import tempfile
import unittest
import zipfile
from pathlib import Path

import common  # 먼저여야 한다: tools를 찾는 길에 넣기 전에 build를 부르면 build 폴더가 잡힌다
import build
import package
import sign
from common import row
from devenv import BUILD, ROOT

FILES = {'winmm.dll', 'diavo_lang/ko.txt', 'diavo_lang/en.txt', 'diavo_lang/ko.pic', 'diavo_lang/en.pic',
         'diavo_lang/hangul.otf', 'diavo_lang/NanumSquareB.ttf', 'diavo_lang/GmarketSansTTFMedium.ttf',
         'diavo_lang/README.txt', 'diavo_lang/README-en.txt', 'diavo_lang/LICENSE-font.txt', 'diavo_lang/LICENSE-MinHook.txt',
         'diavo_lang/version.txt'}
NEWS = 'version: {}\nko: 소식\nen: news\nja: お知らせ\n'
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
        # zip의 시각은 2초 단위라, 잇달아 두 번 만들어서는 지금 시각을 적어도 같게 나온다
        year, month, _ = map(int, self.version().split('.'))
        with zipfile.ZipFile(self.zip) as z:
            self.assertEqual({info.date_time for info in z.infolist()}, {(year, month, 1, 0, 0, 0)})

    def version(self):
        return self.zip.stem.split('-')[-1]

    def listed(self, text):
        """version.txt의 내용을 (버전, {이름: 해시})로"""
        first, *lines = text.decode('ascii').removesuffix('\n').split('\n')
        return first.removeprefix('version: '), {name: digest for digest, name in (s.split('  ') for s in lines)}

    def test_version_file_lists_exactly_what_was_packed(self):
        with zipfile.ZipFile(self.zip) as z:
            version, sums = self.listed(z.read('diavo_lang/version.txt'))
            packed = {name: hashlib.sha256(z.read(name)).hexdigest() for name in z.namelist() if name != 'diavo_lang/version.txt'}
        self.assertEqual((version, sums), (self.version(), packed))

    def test_build_leaves_a_version_file_for_the_in_game_tests(self):
        left = (build.DIST / 'diavo_lang' / 'version.txt').read_bytes()
        with zipfile.ZipFile(self.zip) as z:
            self.assertEqual(left, z.read('diavo_lang/version.txt'))      # 줄의 순서까지 같다
        version, sums = self.listed(left)
        self.assertEqual(version, self.version())
        self.assertEqual(sums, {name: hashlib.sha256((build.DIST / name).read_bytes()).hexdigest() for name in FILES - {'diavo_lang/version.txt'}})

    def test_the_loader_can_install_it(self):
        """만든 묶음을 게임 안에서 설치하는 코드로 빈 폴더에 깔아 본다. 만든 winmm.dll을 우리 것으로 알아보는지도 본다"""
        out = subprocess.run([str(BUILD / 'tests' / 'test_replace.exe')], env={**os.environ, 'DIAVO_ZIP': str(self.zip)}, capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=60)
        self.assertEqual((out.returncode, re.findall(r'installed: (\d+) files, version (\S+)', out.stdout)), (0, [(str(len(FILES) - 1), self.version())]), out.stdout[-2000:])

    def with_key(self, secret):
        """winmm.dll에 secret의 공개 열쇠가 든 묶음. 진짜 로더는 source.c의 열쇠를 품는다"""
        out = self.folder / 'keyed' / self.zip.name
        out.parent.mkdir(exist_ok=True)
        with zipfile.ZipFile(self.zip) as old, zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as new:
            for name in old.namelist():
                new.writestr(name, old.read(name) + (sign.public(secret) if name == 'winmm.dll' else b''))
        return out

    def test_the_loader_reads_what_we_announce(self):
        secret = sign.new()                                             # 시험에만 쓰고 버리는 열쇠
        zip_path = self.with_key(secret)
        body = package.announce(zip_path, secret)
        data = zip_path.read_bytes()
        head = ['diavolo-multilang update 1', f'version: {self.version()}', f'file: {self.zip.name}', f'size: {len(data)}', f'sha256: {hashlib.sha256(data).hexdigest()}']
        lines = body.decode('utf-8').split('\n')
        self.assertEqual((lines[:5], lines[-1]), (head, ''))
        notes = (ROOT / 'docs' / 'news.txt').read_text(encoding='utf-8').split('\n')[1:]
        self.assertEqual(lines[5:-2], [s for s in notes if s])
        self.assertRegex(lines[-2], r'^sign: [0-9a-f]{128}$')
        path = self.folder / 'keyed' / 'update.txt'
        path.write_bytes(body)
        env = {**os.environ, 'DIAVO_UPDATE': str(path), 'DIAVO_UPDATE_KEY': sign.public(secret).hex()}
        out = subprocess.run([str(BUILD / 'tests' / 'test_news.exe')], env=env, capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=60)
        ko = sum(s.startswith('ko: ') for s in notes)
        self.assertEqual((out.returncode, re.findall(r'update: (\S+) (\S+) (\d+) (\d+) notes (\w+)', out.stdout)),
                         (0, [(self.version(), self.zip.name, str(len(data)), str(ko), hashlib.sha256(data).hexdigest())]), out.stdout[-2000:])

    def test_does_not_announce_what_players_could_not_update_from(self):
        """로더에 다른 열쇠가 들어 있으면, 그 판을 깐 사람은 다음 업데이트를 영영 받지 못한다"""
        with self.assertRaises(SystemExit):
            package.announce(self.zip, sign.new())
        with self.assertRaises(SystemExit):
            package.announce(self.with_key(sign.new()), sign.new())

    def test_does_not_announce_more_than_the_loader_takes(self):
        secret = sign.new()
        big = self.folder / 'big.zip'
        with zipfile.ZipFile(big, 'w') as z:                              # 압축하지 않고 담아 32MB를 넘긴다
            z.writestr('winmm.dll', sign.public(secret)); z.writestr('diavo_lang/version.txt', f'version: {self.version()}\n'); z.writestr('more', bytes(32 << 20))
        with self.assertRaisesRegex(SystemExit, '32MB'):
            package.announce(big, secret)

    def test_update_file_is_made_only_with_a_key(self):
        secret = sign.new()
        zip_path = self.with_key(secret)
        update = zip_path.with_name('update.txt')
        for key, stops in ((None, False), (sign.new(), True)):
            update.write_bytes(b'old news')                             # 지난번에 만든 것이 남아 있으면 안 된다
            said = io.StringIO()
            with contextlib.redirect_stdout(said), self.assertRaises(SystemExit) if stops else contextlib.nullcontext():
                package.write_update(zip_path, key)
            self.assertFalse(update.exists())
            if key is None:
                self.assertIn('sign.py --new', said.getvalue())
        with contextlib.redirect_stdout(io.StringIO()):
            package.write_update(zip_path, secret)
        self.assertTrue(update.read_bytes().startswith(b'diavolo-multilang update 1\n'))

    def test_stops_when_the_news_is_not_ready(self):
        good = NEWS.format(self.version())
        path = self.folder / 'news.txt'
        bad = {'다른 버전': NEWS.format('2000.1.1'), '버전 줄이 없다': 'ko: a\nen: a\nja: a\n', '말이 빠졌다': good.replace('ja: お知らせ\n', ''),
               '다섯 줄': good + 'ko: 2\nko: 3\nko: 4\nko: 5\n', '61자': good + 'en: ' + 'x' * 61 + '\n', '모르는 말': good + 'fr: nouvelles\n',
               '빈 줄만 있는 말': good.replace('ko: 소식', 'ko: '), '빈 파일': ''}
        for why, text in bad.items():
            with self.subTest(why):
                path.write_text(text, encoding='utf-8')
                with self.assertRaises(SystemExit):
                    package.make(scan=False, folder=self.folder, notes=path)
        path.write_text(good + 'ko: 2\nko: 3\nko: 4\nen: ' + 'x' * 60 + '\n', encoding='utf-8-sig')     # 넉 줄과 60자, 메모장의 BOM은 된다
        package.make(scan=False, folder=self.folder, notes=path)
        self.assertEqual(len(package.news(self.version(), path)), 7)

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
