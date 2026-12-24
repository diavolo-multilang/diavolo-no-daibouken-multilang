import unittest

from common import ROOT, STRINGS, tsv
import analyze
import devenv

EXE = {k: v / 'diavo.exe' for k, v in devenv.GAMES.items()}


@unittest.skipUnless(EXE['10'].exists() and EXE['03'].exists(), '원본 게임이 없음')
class Analyze(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        names = {r.ja for r in tsv.load(STRINGS)} if STRINGS.exists() else set()
        cls.found = {b: {f.ja: f for f in analyze.scan(EXE[b], names)} for b in ('10', '03')}

    def test_finds_menu_text_in_both_builds(self):
        for found in self.found.values():
            self.assertIn('冒険に出る', found); self.assertIn('終了', found)

    def test_reads_the_size_of_the_destination(self):
        self.assertEqual(self.found['10']['開始地点'].limit, 9)
        self.assertEqual(self.found['10']['亀の中に入った'].limit, 40)
        self.assertEqual(self.found['10']['はずさないと能力を消せません。'].limit, 40)      # 건너뛴 뒤에 복사한다
        self.assertIsNone(self.found['10']['冒険に出る'].limit)                  # 화면에 바로 그린다

    def test_leaves_out_library_messages_numbers_and_letters_the_game_handles_one_by_one(self):
        for ja in ('エラーコード %x', '瓏M', '★%d', 'は', 'ぱ', '赴'):
            self.assertNotIn(ja, self.found['10'])

    def test_finds_dungeon_names_stored_in_place(self):
        slots = [f for f in self.found['10'].values() if f.in_place]
        self.assertEqual(len(slots), 29); self.assertTrue(all(f.limit <= 30 for f in slots))
        self.assertEqual(len([f for f in self.found['03'].values() if f.in_place]), 27)

    def test_reads_the_sentences_the_game_keeps_encrypted(self):
        locked = analyze.locked(EXE['10'])
        self.assertEqual(len(locked), 85); self.assertEqual(sorted(locked), sorted(analyze.locked(EXE['03'])))
        self.assertLess({'空腹のため', '鉄獄から帰還', 'KING＆QUEEN', '「同じタイプのスタンド！」'}, set(locked))
        self.assertNotIn('ChangeWindowModeA', locked)                       # 함수 이름이다
        self.assertEqual(set(locked) - {r.ja for r in tsv.load(STRINGS) if r.kind == 'data'}, set())


if __name__ == '__main__':
    unittest.main()
