import unittest

from common import STRINGS, tsv
import check
import codes

NEVER = {'白', '水', '橙', '茶', '問題', '問題\\*.btq', '問題\\%s.btq', 'さんが接続しました', '＃ログイン＃', 'ＭＳ ゴシック', 'MS ゴシック', 'ＭＳ Ｐゴシック'}


class RepositoryTable(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = tsv.load(STRINGS)

    def test_is_clean(self):
        errors, _ = check.run(self.rows)
        self.assertEqual(errors, [])

    def test_keeps_every_imported_line(self):
        self.assertGreaterEqual(sum(1 for r in self.rows if r.ko), 4609)

    def test_marks_what_must_not_be_translated(self):
        kind = {r.ja: r.kind for r in self.rows}
        self.assertEqual({ja for ja in NEVER if kind.get(ja) != 'never'}, set())
        self.assertEqual({ja for ja in '赤紫青緑黄' if kind.get(ja) != 'push'}, set())
        self.assertEqual([r.ja for r in self.rows if r.ja.startswith(('話文', '行橙')) and r.kind != 'never'], [])

    def test_borrowed_kanji_never_appear_in_the_game(self):
        borrowed = {v.decode('cp932') for v in codes.TABLE.values() if v[0] < 0xF0}
        self.assertEqual({c for r in self.rows for c in r.ja} & borrowed, set())


if __name__ == '__main__':
    unittest.main()
