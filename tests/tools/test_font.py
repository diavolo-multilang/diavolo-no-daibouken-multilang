import hashlib
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import codes
from fontTools.ttLib import TTFont

ASSETS = ROOT / 'assets'
FONT = ASSETS / 'hangul.otf'
# 만든 곳에서 내놓은 파일 그대로인 글꼴. 이름이 보호되어 있어서, 한 바이트라도 고치면 그 이름으로 나누어 줄 수 없다
UNCHANGED = {'NanumSquareB.ttf': 'f737d58294faec9c632189af3a2a3e48e49c03c0256de09db61e879e2857bfbf',
             'GmarketSansTTFMedium.ttf': 'c6b9a2c10bfdb55975948ce191f9cf638955b5cfdc99149969add5b579262fc1'}


class HangulFont(unittest.TestCase):
    def test_has_every_character_we_can_encode(self):
        for name in ('hangul.otf', *UNCHANGED):
            with self.subTest(name):
                cmap = TTFont(ASSETS / name).getBestCmap()
                self.assertEqual([c for c in codes.TABLE if ord(c) not in cmap], [])

    def test_the_other_fonts_are_not_modified(self):
        self.assertEqual({n: hashlib.sha256((ASSETS / n).read_bytes()).hexdigest() for n in UNCHANGED}, UNCHANGED)

    def test_has_its_own_name_so_it_never_collides_with_an_installed_font(self):
        names = {str(n) for n in TTFont(FONT)['name'].names if n.nameID in (1, 4, 6)}
        self.assertEqual(names, {'DiavoHangul'})

    def test_is_small_and_carries_its_license(self):
        self.assertLess(FONT.stat().st_size, 3_000_000)
        self.assertIn('SIL Open Font License', str(TTFont(FONT)['name'].getDebugName(13)))
        text = (ASSETS / 'OFL.txt').read_text(encoding='utf-8')
        for words in ('SIL OPEN FONT LICENSE Version 1.1', 'hangul.otf', *UNCHANGED, 'Adobe', 'NAVER Corporation', 'eBay Korea'):
            self.assertIn(words, text)


if __name__ == '__main__':
    unittest.main()
