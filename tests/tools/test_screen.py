import ctypes
import sys
import unittest

from common import STRINGS, tsv
import screen


class Screen(unittest.TestCase):
    def test_width_adds_up_the_letters(self):
        self.assertEqual([screen.width(13, t) for t in ('', 'A', '가', '「', '漢', 'A 가')], [0, 9, 15, 17, 17, 33])       # 고정폭: 반각 9, 전각 17, 한글 15
        self.assertGreater(screen.width(3, 'WWW'), screen.width(3, 'iii'))                                             # 글자마다 폭이 다른 글꼴
        self.assertEqual((screen.width(4, 'Wi가'), screen.width(6, 'Wi가')), (screen.width(3, 'Wi가'), screen.width(5, 'Wi가')))     # 테두리만 다른 글꼴

    def test_every_place_belongs_to_a_row(self):
        rows = {r.id: r for r in tsv.load(STRINGS) if r.kind != 'never'}
        places = screen.places()
        self.assertEqual(set(places) - set(rows), set())
        self.assertGreater(sum(p.name == '능력 줄' for v in places.values() for p in v), 100)
        self.assertEqual([k for k, v in places.items() if len({p.font for p in v}) != len(v) or any(p.room <= 0 for p in v)], [])     # 한 글꼴에 좁은 자리 하나만 적는다

    def test_table_matches_the_fonts_of_windows(self):
        if sys.platform != 'win32' or not screen.installed():
            self.skipTest('MS 고딕이 없는 컴퓨터')
        self.assertEqual(screen.measure(), screen.letters())


if __name__ == '__main__':
    unittest.main()
