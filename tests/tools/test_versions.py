import hashlib
import subprocess
import unittest
from pathlib import Path

import common
import devenv
import gen_tables

ROWS = gen_tables.build_rows()     # 버전, 날짜, 크기, MD5, 파일, 번역
GAME_FILE_SUFFIXES = ('.exe', '.dat', '.wolf', '.dll', '.bin', '.lzh')


def translated(version):
    """번역이 되는 버전의 줄. 한 버전에 여러 줄이 있을 수 있어서 o가 붙은 줄을 고른다"""
    return next(r for r in ROWS if r[0] == version and r[5] == 'o')


class Table(unittest.TestCase):
    def test_every_row_is_well_formed(self):
        for cells in ROWS:
            version, date, size, md5, name, translated = cells
            with self.subTest(version=version):
                self.assertRegex(version, r'^(0\.\d{2}|0\.16-\d{2}( [A-Z][A-Za-z ]*)?)$')
                self.assertRegex(date, r'^(\d{4}-\d{2}-\d{2})?$')
                self.assertRegex(size, r'^(\d+)?$')
                self.assertRegex(md5, r'^[0-9a-f]{32}$')
                self.assertRegex(name, r'^diavo[A-Za-z]?\.exe$')
                self.assertIn(translated, ('', 'o'))

    def test_md5_is_unique(self):
        md5s = [cells[3] for cells in ROWS]
        self.assertEqual(len(md5s), len(set(md5s)))

    def test_at_least_130_builds(self):
        self.assertGreaterEqual(len(ROWS), 130)

    def test_only_the_three_builds_that_the_loader_translates_are_marked(self):
        self.assertEqual(sorted(cells[0] for cells in ROWS if cells[5] == 'o'), ['0.16-03', '0.16-10', '0.16-12 The Run'])

    def test_generated_table_has_every_row(self):
        text = gen_tables.builds_text(ROWS)
        self.assertIn(f'#define BUILD_COUNT {len(ROWS)}\n', text)
        self.assertEqual(text.count('{{0x'), len(ROWS))

    def test_game_on_this_pc_0_16_03_has_the_table_md5(self):
        self.check_game('03', '0.16-03')

    def test_game_on_this_pc_0_16_10_has_the_table_md5(self):
        self.check_game('10', '0.16-10')

    def test_game_on_this_pc_0_16_12_has_the_table_md5(self):
        self.check_game('run', '0.16-12 The Run')

    def check_game(self, key, version):
        exe = devenv.GAMES[key] / 'diavo.exe'
        if not exe.exists():
            self.skipTest('이 PC에 게임 파일이 없다')
        self.assertEqual(translated(version)[3], hashlib.md5(exe.read_bytes()).hexdigest())
        self.assertEqual(translated(version)[2], str(exe.stat().st_size))

    def test_no_game_files_are_in_the_repository(self):
        tracked = subprocess.run(['git', 'ls-files'], cwd=common.ROOT, capture_output=True, text=True, encoding='utf-8', check=True).stdout.splitlines()
        self.assertEqual([p for p in tracked if Path(p).suffix.lower() in GAME_FILE_SUFFIXES], [])


if __name__ == '__main__':
    unittest.main()
