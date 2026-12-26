import contextlib
import io
import sys
import unittest
from unittest import mock

from common import row
import check
import screen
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
        self.assertEqual(names(row('%sは倒れた', '%s은(는) 쓰러졌다', limit=20), which=1), ['may-overflow'])

    def test_a_particle_mark_counts_as_one_particle(self):      # "을(를)"은 화면에서 한 글자로 줄어든다
        self.assertEqual(names(row('%sを拾った', '%s을(를) 주웠다.', limit=40), which=1), [])
        self.assertEqual(names(row('%sを使った', '%s을(를) 사용했다.', limit=40), which=1), ['may-overflow'])
        self.assertEqual(names(row('%sになった', '%s(으)로 바뀐다', limit=41), which=1), [])
        self.assertEqual(names(row('%sになった', '%s(으)로 바뀐다', limit=40), which=1), ['may-overflow'])

    def test_the_note_tells_which_names_come_in(self):
        def warned(note):
            return names(row('%sに', '%s에게 달라붙었다!', limit=40, note=note), which=1)
        self.assertEqual(warned(''), ['may-overflow'])                                       # 모르면 가장 긴 아이템 이름으로 본다
        self.assertEqual(warned('%s: 적 이름'), [])
        self.assertEqual(warned('%s: 색 이름'), [])

    def test_names_follow_the_glossary(self):
        terms = {'ディアボロ': '디아볼로', 'キングクリムゾン': '킹 크림슨', 'レクイエム': '레퀴엠', 'ラット': '랫', '波紋': '파문'}
        def missing(ja, ko, **more):
            return [w[2] for w in check.run([row(ja, ko, **more)], {'ko': terms})[1] if w[1] == 'term']
        self.assertIn('디아볼로', missing('ﾃﾞｨｱﾎﾞﾛのDISC', '디아보로 DISC')[0])                # 반각 가타카나도 같은 이름이다
        self.assertEqual(missing('ｷﾝｸﾞ･ｸﾘﾑｿﾞﾝとキングクリムゾン', '킹 크림슨과 킹 크림슨'), [])   # 가운뎃점은 있어도 없어도 된다
        self.assertEqual(len(missing('キング・クリムゾン・レクイエム', '킹크림슨 진혼곡')), 2)   # 띄어쓰기도 용어표와 같아야 한다
        self.assertEqual(missing('プラットホーム', '승강장'), [])                               # 다른 낱말의 일부
        self.assertEqual(missing('波紋疾走', '오버드라이브', note='용어: 기술 이름은 오버드라이브'), [])

    def test_english_names_follow_the_glossary(self):
        terms = {'キラークイーン': 'Killer Queen', '罠': 'trap'}
        def missing(ja, en, **more):
            return [w[2] for w in check.run([row(ja, en=en, **more)], {'ko': {'罠': '함정'}, 'en': terms})[1] if w[1] == 'term']
        self.assertIn('Killer Queen', missing('ｷﾗｰｸｲｰﾝのDISC', 'Deadly Queen DISC')[0])
        self.assertEqual(missing('罠だ！', 'TRAP!'), [])                                       # 문장의 처음이나 외치는 말에서는 대문자로 쓴다
        self.assertEqual(missing('罠だ！', 'Watch out!', note='term: the line has no room'), [])
        self.assertEqual(len(missing('罠だ！', 'Watch out!', note='용어: 한국어만의 이유')), 1)

    def test_korean_uses_no_japanese_and_no_wide_letters(self):
        def wrong(ko):
            return names(row('あ', ko, note='괄호: 글자만 본다'))
        self.assertEqual([wrong(ko) for ko in ('は', 'ゴ', 'ﾊ', '開始', '々', '１', 'Ａ', '공격：3', '（가）', '가！', '＋3', '\t가')], [['character']] * 12)      # 탭은 게임 글꼴에서 네모로 나온다
        self.assertEqual([wrong(ko) for ko in ('50％ 1개', '「가…」', '『나・다』 ★ ♪', '가\n나')], [[]] * 4)      # 반각 %는 게임이 서식으로 읽는다

    def test_english_uses_only_plain_letters(self):
        def wrong(en):
            return names(row('あ', en=en))
        self.assertEqual([wrong(en) for en in ('Café', '“Hi”', 'It’s', 'Wait…', '가', 'Ａ', 'a\\b', 'tab\there')], [['character']] * 8)      # 게임에 없거나 전각으로 벌어지고, 역슬래시는 ¥로 보인다
        self.assertEqual([wrong(en) for en in ("It's 50％ off! ♪", '☆ "Hi" ~ (x) → 1/2', 'two\nlines')], [[]] * 3)

    def test_korean_brackets_follow_the_original(self):          # 대사의 짝이 맞는지, 번역이 한 줄씩 밀리지 않았는지 본다
        def wrong(ja, ko, **more):
            return names(row(ja, ko, **more))
        self.assertEqual(wrong('『屋敷幽霊』を調べている」', '데드맨즈 키라「지금 누군가의 의뢰로'), ['bracket'])      # 앞줄의 번역이 들어와 있다
        self.assertEqual(wrong('ﾃﾞｨｱﾎﾞﾛ｢えっ｣', '디아볼로「뭐?'), ['bracket'])
        self.assertEqual(wrong('ﾃﾞｨｱﾎﾞﾛ｢えっ｣', '디아볼로「뭐?」'), [])                        # 반각 괄호도 같은 괄호다
        self.assertEqual(wrong('バオーのコミックスだ', '『바오』 만화책이다.'), ['bracket'])
        self.assertEqual(wrong('バオーのコミックスだ', '『바오』 만화책이다.', note='괄호: 책 이름을 묶는다'), [])
        self.assertEqual(names(row('「えっ」', en='"Huh?"')), [])                               # 영어는 따옴표를 쓴다

    def test_text_must_fit_its_place_on_the_screen(self):
        def wide(ko, font, room, ja='最高記録'):
            r = row(ja, ko)
            return [e[1:] for e in check.run([r], {}, {r.id: [screen.Place('창', font, room)]})[0]]
        self.assertEqual(wide('가 나', 13, 39), [])                                          # 15 + 9 + 15픽셀
        (name, text), = wide('가 나', 13, 38)
        self.assertEqual(name, 'too-wide'); self.assertIn('창', text); self.assertIn('39', text); self.assertIn('38', text)
        self.assertEqual([len(wide('%d점', 13, room, '%d点')) for room in (42, 41)], [0, 1])     # 수는 세 자리로 본다
        self.assertEqual([len(wide('%s을(를)', 13, room, '%sを')) for room in (15, 14)], [0, 1])  # 이름은 길이를 모르므로 빼고, 조사는 하나만 센다

    def test_a_text_without_a_place_must_fit_the_message_window(self):
        def wide(ko, **more):
            return names(row('あ', ko, **more))
        self.assertEqual((wide('가' * 19, limit=40), wide('가' * 21)), ([], ['too-wide']))           # 글꼴 3으로 312픽셀
        self.assertEqual((wide('W' * 22, limit=40), wide('W' * 22, limit=30)), ([], ['too-wide']))       # 칸이 20이나 30바이트면 이름이다: 285픽셀
        self.assertEqual(wide('가' * 20 + '\n' + '가' * 20), [])                                    # 줄마다 따로 잰다

    def test_a_cause_of_death_is_measured_with_the_word_around_it(self):
        cause, frame = row('餓死して', '굶어서', limit=40), row('%s死亡', '%s 사망', limit=50)
        def wide(room):
            return [e[1] for e in check.run([cause, frame], {}, {cause.id: [screen.Place('사망 목록', 13, room)]})[0]]
        self.assertEqual((wide(84), wide(83)), ([], ['too-wide']))                            # 굶어서 45 + 빈칸 9 + 사망 30

    def test_glossary_file(self):
        self.assertEqual((tsv.glossary()['ディアボロ'], tsv.glossary('en')['ディアボロ']), ('디아볼로', 'Diavolo'))
        self.assertNotIn('', tsv.glossary('en').values())                                     # 영어를 정하지 않은 말은 견주지 않는다


class Main(unittest.TestCase):
    """명령으로 부를 때. 표에는 한 줄만 있다"""
    def main(self, **modules):
        out = io.StringIO()
        with mock.patch.object(tsv, 'load', lambda *_: [row('あ', '가')]), mock.patch.dict(sys.modules, modules), contextlib.redirect_stdout(out):
            return check.main(), out.getvalue()

    def test_texts_in_pictures_are_checked_too(self):
        code, out = self.main()                                                          # 던전 이름의 번역이 표에 없으니 그림의 글도 비어 있다
        self.assertEqual(code, 1); self.assertIn('오류 picture [pictures.tsv] name-', out); self.assertIn('ko 글이 없다', out)

    def test_works_without_pillow(self):
        code, out = self.main(pictures=None)                                             # 표만 고치는 사람에게는 파이썬만 있어도 된다
        self.assertEqual(code, 0); self.assertIn('Pillow', out)


if __name__ == '__main__':
    unittest.main()
