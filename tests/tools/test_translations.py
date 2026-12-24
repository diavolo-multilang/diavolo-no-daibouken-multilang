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

    def test_has_every_name_from_the_data_files(self):
        data = [r for r in self.rows if r.kind == 'data']; causes = [r for r in data if r.note.startswith('사망 원인')]
        self.assertEqual((len(data) - len(causes), len(causes)), (236, 297)); self.assertEqual([r.ja for r in data if not r.ko or not r.limit], [])

    def test_the_game_finds_the_part_it_shortens(self):
        ko = {r.ja: r.ko for r in self.rows}                    # 자리가 좁으면 게임이 이 부분을 이름에서 찾아 S, BB로 바꾼다
        self.assertIn(ko['ｻｲﾚﾝﾄ'], ko['ｲﾝ･ｱ･ｻｲﾚﾝﾄ･ｳｪｲのDISC']); self.assertIn(ko['ﾎﾞｰﾙﾌﾞﾚｲｶｰ'], ko['ﾎﾞｰﾙﾌﾞﾚｲｶｰ&ｽｷｬﾝのDISC'])

    def test_borrowed_kanji_never_appear_in_the_game(self):
        borrowed = {v.decode('cp932') for v in codes.TABLE.values() if v[0] < 0xF0}
        self.assertEqual({c for r in self.rows for c in r.ja} & borrowed, set())


if __name__ == '__main__':
    unittest.main()
