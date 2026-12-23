import unittest

from common import row
import check


def names(*rows, which=0):
    return [e[1] for e in check.run(list(rows))[which]]


class Check(unittest.TestCase):
    def test_errors(self):
        self.assertEqual(names(row('開始地点', '시작 지점', limit=9)), ['too-long'])         # 10바이트가 필요하다
        self.assertEqual(names(row('開始地点', '시작지점', limit=9)), [])
        self.assertEqual(names(row('%sは%dの', '%d의 %s')), ['format'])
        self.assertEqual(names(row('%sは%dの', '%s은 %d의')), [])
        self.assertEqual(names(row('%-3d点 %5.1f%%', '%-3d점 %5.1f%%')), [])
        self.assertEqual(names(row('%d%%', '%d%')), ['format'])
        self.assertEqual(names(row('あ', '100%')), ['format'])          # 게임이 서식으로 읽는 문장일 수 있다. 전각 ％를 쓴다
        self.assertEqual(names(row('100%', '100% 다')), ['format'])
        self.assertEqual(names(row('あ', '100％')), [])
        self.assertEqual(names(row('白', '하양', kind='never')), ['never'])
        self.assertEqual(names(row('あ', '뷁')), ['character'])
        self.assertEqual(names(row('100%', '100%')), [])                                     # 서식이 아닌 %
        self.assertEqual(names(row('あ', '가'), row('あ', '나')), ['duplicate'])

    def test_japanese_must_not_be_edited(self):
        self.assertEqual(names(row('あ', '가')._replace(ja='い')), ['id'])                    # 원문을 고치면 게임의 문장과 맞지 않는다

    def test_untranslated_rows_are_fine(self):
        self.assertEqual(check.run([row('あ', limit=1), row('%s')]), ([], []))

    def test_every_language_is_checked(self):
        self.assertEqual(names(row('開始地点', en='Start point', limit=9)), ['too-long'])

    def test_error_names_the_row_and_the_problem(self):
        (rid, name, text), = check.run([row('開始地点', '시작 지점', limit=9)])[0]
        self.assertEqual(rid, row('開始地点').id); self.assertIn('10', text); self.assertIn('9', text)

    def test_warnings(self):
        self.assertEqual(names(row('%sは倒れた', '%s은(는) 쓰러졌다', limit=20), which=1), ['may-overflow', 'wide'])
        self.assertEqual(names(row('短い', '짧지 않다'), which=1), ['wide'])
        self.assertEqual(names(row('ゴゴゴゴ', 'ゴ 고고'), which=1), ['kana'])


if __name__ == '__main__':
    unittest.main()
