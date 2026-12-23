import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import codes
from fontTools.ttLib import TTFont

FONT = ROOT / 'assets' / 'hangul.otf'


class HangulFont(unittest.TestCase):
    def test_has_every_character_we_can_encode(self):
        cmap = TTFont(FONT).getBestCmap()
        self.assertEqual([c for c in codes.TABLE if ord(c) not in cmap], [])

    def test_has_its_own_name_so_it_never_collides_with_an_installed_font(self):
        names = {str(n) for n in TTFont(FONT)['name'].names if n.nameID in (1, 4, 6)}
        self.assertEqual(names, {'DiavoHangul'})

    def test_is_small_and_carries_its_license(self):
        self.assertLess(FONT.stat().st_size, 3_000_000)
        self.assertIn('SIL Open Font License', str(TTFont(FONT)['name'].getDebugName(13)))
        self.assertIn('SIL OPEN FONT LICENSE Version 1.1', (ROOT / 'assets' / 'OFL.txt').read_text(encoding='utf-8'))


if __name__ == '__main__':
    unittest.main()
