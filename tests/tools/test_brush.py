"""tools/brush.py와 tools/effects.py: 글꼴 없이 붓 획으로 효과음을 쓴다"""
import unittest

import common  # noqa: F401  tools를 찾는 길을 더한다
import brush
import effects
import lettering
import pictures

WORDS = '콰지직촤악퍼어푸확빠가처철벅푸슉차키잉쩌적샤부냐화르륵짜자안슈팟캬밧쿠궁질퍽퍼덕딸깍욱와락앙꽈위새근쿨활디요용치익휘바쾅착고도두우웅랄리호'


def drawn(ch, w=26, h=28, pen=3, **more):
    return lettering.Canvas((60, 60)).shapes(brush.polygons(ch, 30, 30, w, h, pen, slant=0, rise=0, **more)).mask()


def runs(line):
    """이어진 잉크의 수"""
    return sum(1 for a, b in zip([0, *line], line) if b and not a)


def box(dots):
    xs, ys = [x for x, _ in dots], [y for _, y in dots]; return min(xs), min(ys), max(xs) + 1, max(ys) + 1


class Brush(unittest.TestCase):
    def test_a_syllable_is_taken_apart(self):
        self.assertEqual([brush.jamo(ch) for ch in '콰직르'], [('ㅋ', 'ㅘ', ''), ('ㅈ', 'ㅣ', 'ㄱ'), ('ㄹ', 'ㅡ', '')])

    def test_a_letter_fills_the_box_it_is_given(self):
        for ch in dict.fromkeys(WORDS):
            box = drawn(ch).getbbox()
            self.assertLessEqual(max(abs(a - b) for a, b in zip(box, (17, 16, 43, 44))), 2, (ch, box))

    def test_strokes_of_a_crowded_letter_stay_apart(self):
        """붓이 굵어도 획 사이의 바탕이 보여야 읽힌다"""
        for ch, bars in (('르', 4), ('리', 3), ('드', 3), ('므', 3)):
            mask = drawn(ch, 15, 15, 5)
            self.assertEqual(max(runs([mask.getpixel((x, y)) for y in range(60)]) for x in range(60)), bars, ch)

    def test_a_letter_leans(self):
        """slant는 위쪽을 오른쪽으로, rise는 오른쪽을 위로"""
        def middle(mask, y):
            xs = [x for x in range(60) if mask.getpixel((x, y))]; return sum(xs) / len(xs)
        up = lettering.Canvas((60, 60)).shapes(brush.polygons('ㅣ', 30, 30, 10, 40, 3, slant=.3, rise=0)).mask()
        self.assertGreater(middle(up, 14) - middle(up, 46), 6)

    def test_a_letter_that_has_no_strokes_is_named(self):
        with self.assertRaisesRegex(ValueError, '뷁'):
            drawn('뷁')


class Flow(unittest.TestCase):
    """왼쪽 위에서 오른쪽 아래로 작아지며 내려가는 글"""

    def test_letters_step_down_to_the_right_and_get_smaller(self):
        boxes = [box(dots) for dots in effects.flow((40, 40), '콰지직!')]
        self.assertEqual(len(boxes), 4)
        for (a, b, c, d), (e, f, g, h) in zip(boxes, boxes[1:]):
            self.assertGreater(e + g, a + c); self.assertGreaterEqual(f + h, b + d)
        heights = [d - b for _, b, _, d in (box(dots) for dots in effects.flow((40, 40), '가가가'))]
        self.assertGreater(heights[0], heights[1]); self.assertGreater(heights[1], heights[2])

    def test_letters_leave_a_dot_between_them_and_at_the_edge(self):
        """사이에 테두리가 지나갈 한 점은 있어야 한다"""
        for text in ('콰지직!', '촤악!', '랄리호~', '부냐아아!'):
            letters = effects.flow((40, 40), text); every = set().union(*letters)
            self.assertEqual(len(every), sum(map(len, letters)), text)
            self.assertTrue(all(1 <= x <= 38 and 1 <= y <= 38 for x, y in every), text)
            for i, one in enumerate(letters):
                others = set().union(*letters[:i], *letters[i + 1:])
                self.assertFalse(others & {(x + a, y + b) for x, y in one for a, b in ((0, 1), (1, 0), (0, -1), (-1, 0))}, text)

    def test_a_short_word_is_written_bigger(self):
        tall = lambda text: box(effects.flow((40, 40), text)[0])
        (_, a, _, b), (_, c, _, d) = tall('푹'), tall('부냐아아!')
        self.assertGreater(b - a, d - c)

    def test_a_word_can_go_on_in_a_second_row(self):
        """원래 글자가 네모를 가득 채운 그림에 쓴다. 비스듬히 내려가면 두 귀퉁이가 비어 원래보다 작아 보인다"""
        for text, first in (('화르륵!', 2), ('콰지직!', 2), ('짜자아안~', 2)):
            down, rows = effects.flow((40, 40), text), effects.flow((40, 40), text, fold=True); self.assertGreater(sum(map(len, rows)), 1.15 * sum(map(len, down)), text)
            at = [(a + c, b + d) for a, b, c, d in map(box, rows)]; self.assertLess(at[first][0], at[first - 1][0], text); self.assertGreater(at[first][1], max(y for _, y in at[:first]) + 10, text)
            for row in (at[:first], at[first:]):
                self.assertEqual([x for x, _ in row], sorted(x for x, _ in row), text)


class Words(unittest.TestCase):
    def test_a_word_of_another_length_is_drawn_whole(self):
        """자리를 정해 둔 그림도 표의 말을 바꾸면 모두 그려야 한다"""
        for name, size, word in (('fx-doon', (255, 112), '두우웅―!'), ('fx-don', (130, 150), '두웅!'), ('fx-go-1', (80, 80), '고'), ('fx-suu-1', (40, 40), '새근새근'), ('fx-guruu', (40, 40), '으르르…')):
            self.assertNotEqual(effects.draw(name, size, word).tobytes(), effects.draw(name, size, word + '아').tobytes(), name)

    def test_a_long_word_is_still_quick(self):
        for size in ((40, 40), (24, 36), (40, 28)):
            ways = len(list(effects.directions(9, size))); self.assertLessEqual(ways, 64)

    def test_a_word_fills_the_place_of_the_original(self):
        """원래 글자가 있던 자리만큼만, 그 자리를 채우게. 좁고 긴 자리에서도 그렇다"""
        for name, size, word, area in (('fx-sukaa', (40, 40), '샤악!', (7, 2, 31, 38)), ('fx-butsuri', (40, 40), '푸슉!', (0, 6, 40, 34)), ('fx-gu', (40, 40), '꽉!', (10, 9, 32, 32)), ('fx-kachi', (40, 40), '달칵', (10, 11, 31, 30)),
                                       ('fx-suu-3', (40, 40), '쌕쌕', (0, 0, 29, 13)), ('fx-throw-baguo-3', (40, 40), '바쾅!', (8, 15, 30, 39)), ('fx-mera', (40, 40), '활활', (3, 1, 38, 39)), ('fx-don', (130, 150), '두웅!', (15, 9, 122, 140)), ('fx-don', (130, 150), '두우웅!', (15, 9, 122, 140))):
            x, y, w, h = pictures.extent(pictures.dots(effects.draw(name, size, word, area))); a, b, c, d = area
            self.assertTrue(a - 2 <= x and b - 2 <= y and x + w <= c + 2 and y + h <= d + 2, (name, word, (x, y, w, h)))
            self.assertGreater(w * h, .8 * (c - a) * (d - b), (name, word, (x, y, w, h)))

    def test_words_are_as_heavy_as_originals_that_fill_the_square(self):
        """원래 글자가 두 줄로 네모를 가득 채운 그림들. 자리만 같고 비어 있으면 작아 보인다"""
        for r in pictures.load():
            if r.id in ('fx-dojaan', 'fx-gobbaon', 'fx-bagyao', 'fx-dogushaa', 'fx-dogushaa-dark', 'fx-bashaa'):
                x, y, w, h = r.letters; self.assertGreater(len(pictures.dots(effects.draw(r.id, r.size, r.texts['ko'], (x, y, x + w, y + h)))), .44 * w * h, r.id)

    def test_thrown_words_keep_their_shape_while_they_get_smaller(self):
        boxes = [pictures.extent(pictures.dots(effects.draw(f'fx-throw-doggon-{i + 1}', (40, 40), '콰광!', (40 - n, 40 - n, 40, 40)))) for i, n in enumerate((40, 31, 23, 15))]
        self.assertEqual(sorted((w for _, _, w, _ in boxes), reverse=True), [w for _, _, w, _ in boxes]); self.assertTrue(all(.7 < w / h < 1.4 for _, _, w, h in boxes), boxes)


if __name__ == '__main__':
    unittest.main()
