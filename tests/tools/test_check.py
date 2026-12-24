import unittest

from common import row
import check
import tsv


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

    def test_particle_marks_need_a_name_or_number_before_them(self):
        self.assertEqual(names(row('歩いた', '이(가) 걸었다')), ['particle'])                  # 조합하지 않는 문장이라 표시가 화면에 그대로 나온다
        self.assertEqual(names(row('歩いた', '벽(으)로 걸었다')), ['particle'])
        self.assertEqual(names(row('%sが', '%s이(가)'), row('%dを', '%d을(를)'), row('（笑）', '(이히히)')), [])
        self.assertEqual(names(row('%sが', '이(가) %s')), ['particle'])                      # 앞말이 뒤에 있다

    def test_unidentified_names_must_differ(self):
        self.assertEqual(names(row('赤色', '빨간색', kind='data'), row('紅色', '빨간색', kind='data')), ['same-name'])     # 이름으로만 구별하는 물건이다
        self.assertEqual(names(row('赤色', '빨간색', kind='data'), row('赤', '빨간색')), [])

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
        self.assertEqual(names(row('さ し す', 'さ し す'), which=1), [])                     # 일부러 그대로 둔 문장

    def test_a_particle_mark_counts_as_one_particle(self):      # "을(를)"은 화면에서 한 글자로 줄어든다
        self.assertEqual(names(row('%sを拾った', '%s을(를) 주웠다.', limit=40), which=1), ['wide'])
        self.assertEqual(names(row('%sを使った', '%s을(를) 사용했다.', limit=40), which=1), ['may-overflow', 'wide'])
        self.assertEqual(names(row('%sになった', '%s(으)로 바뀐다', limit=41), which=1), ['wide'])
        self.assertEqual(names(row('%sになった', '%s(으)로 바뀐다', limit=40), which=1), ['may-overflow', 'wide'])

    def test_the_note_tells_which_names_come_in(self):
        def warned(note):
            return names(row('%sに', '%s에게 달라붙었다!', limit=40, note=note), which=1)
        self.assertEqual(warned(''), ['may-overflow', 'wide'])                               # 모르면 가장 긴 아이템 이름으로 본다
        self.assertEqual(warned('%s: 적 이름'), ['wide'])
        self.assertEqual(warned('%s: 색 이름'), ['wide'])

    def test_names_follow_the_glossary(self):
        terms = {'ディアボロ': '디아볼로', 'キングクリムゾン': '킹 크림슨', 'レクイエム': '레퀴엠', 'ラット': '랫', '波紋': '파문'}
        def missing(ja, ko, **more):
            return [w[2] for w in check.run([row(ja, ko, **more)], terms)[1] if w[1] == 'term']
        self.assertIn('디아볼로', missing('ﾃﾞｨｱﾎﾞﾛのDISC', '디아보로 DISC')[0])                # 반각 가타카나도 같은 이름이다
        self.assertEqual(missing('ｷﾝｸﾞ･ｸﾘﾑｿﾞﾝとキングクリムゾン', '킹 크림슨과 킹 크림슨'), [])   # 가운뎃점은 있어도 없어도 된다
        self.assertEqual(len(missing('キング・クリムゾン・レクイエム', '킹크림슨 진혼곡')), 2)   # 띄어쓰기도 용어표와 같아야 한다
        self.assertEqual(missing('プラットホーム', '승강장'), [])                               # 다른 낱말의 일부
        self.assertEqual(missing('波紋疾走', '오버드라이브', note='용어: 기술 이름은 오버드라이브'), [])

    def test_glossary_file(self):
        self.assertEqual(tsv.glossary()['ディアボロ'], '디아볼로')


if __name__ == '__main__':
    unittest.main()
