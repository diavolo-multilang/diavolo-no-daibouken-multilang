import re
import unittest

from common import STRINGS, tsv
import build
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
        self.assertEqual((len(data) - len(causes), len(causes)), (236, 298)); self.assertEqual([r.ja for r in data if not r.ko or not r.limit], [])

    def test_the_game_finds_the_part_it_shortens(self):
        for lang in tsv.LANGS:                                  # 자리가 좁으면 게임이 이 부분을 이름에서 찾아 S, BB로 바꾼다
            with self.subTest(lang):
                text = {r.ja: getattr(r, lang) for r in self.rows}
                for part, name in (('ｻｲﾚﾝﾄ', 'ｲﾝ･ｱ･ｻｲﾚﾝﾄ･ｳｪｲのDISC'), ('ﾎﾞｰﾙﾌﾞﾚｲｶｰ', 'ﾎﾞｰﾙﾌﾞﾚｲｶｰ&ｽｷｬﾝのDISC')):
                    self.assertTrue(text[part]); self.assertIn(text[part], text[name])

    def test_every_language_has_the_same_version(self):         # 묶음의 이름과 F9 창의 버전이 어긋나지 않게
        made = {lang: build.version((STRINGS.parent / f'{lang}.header.txt').read_text(encoding='utf-8')) for lang in tsv.LANGS}
        self.assertEqual(len(set(made.values())), 1, made)

    def test_every_language_has_every_label(self):
        """빠진 말은 로더가 영어로 채우므로, 창 하나에 두 언어가 섞인다"""
        source = (STRINGS.parent.parent / 'loader' / 'src' / 'textfile.c').read_text(encoding='utf-8')
        keys = re.findall(r'L"(\w+)"', re.search(r'LABEL_KEYS\[LABELS\] = \{(.+?)\};', source, re.S)[1])
        self.assertGreater(len(keys), 30)
        for lang in tsv.LANGS:
            found = dict(re.findall(r'^# (\w+): (.+)', (STRINGS.parent / f'{lang}.header.txt').read_text(encoding='utf-8'), re.M))
            self.assertEqual([k for k in keys if not found.get(k)], [], lang)

    def test_every_language_is_complete(self):
        left = {'en': ('e435e29c', '8c046350')}                 # 사람이 옮기도록 비워 둔 줄. 게임에는 원문이 나온다
        self.assertEqual({lang: [r.ja for r in self.rows if r.kind != 'never' and not getattr(r, lang) and r.id not in left.get(lang, ())]
                          for lang in tsv.LANGS}, {lang: [] for lang in tsv.LANGS})

    def test_borrowed_kanji_never_appear_in_the_game(self):
        borrowed = {v.decode('cp932') for v in codes.TABLE.values() if v[0] < 0xF0}
        self.assertEqual({c for r in self.rows for c in r.ja} & borrowed, set())


if __name__ == '__main__':
    unittest.main()
