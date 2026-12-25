import struct
import tempfile
import unittest
import zlib
from pathlib import Path

from PIL import Image

from common import row
import erase
import lettering
import pictures

HEAD = 'id\tkind\tsheet\tat\tsize\tletters\tsum\tbase\tja\tko\ten\tnote\n'
RED, BLACK = (200, 0, 0), (0, 0, 0)


def read_pic(data):
    """로더와 따로 만든 읽기. 네모마다 (머리말, 점마다 ('keep',) · ('paint', 색) · ('copy', x, y), 효과음인지)"""
    assert data[:4] == b'DPIC'
    version, count = struct.unpack_from('<HH', data, 4); at, out = 8, []
    assert version == 1
    for _ in range(count):
        sw, sh, w, h, places, sums, colours, effect = struct.unpack_from('<4H4B', data, at); at += 12
        assert effect in (0, 1)
        place = [struct.unpack_from('<HH', data, at + 4 * i) for i in range(places)]; at += 4 * places
        known = list(struct.unpack_from(f'<{sums}I', data, at)); at += 4 * sums
        paint = [tuple(data[at + 4 * i:at + 4 * i + 3]) for i in range(colours)]; at += 4 * colours
        size, = struct.unpack_from('<I', data, at); at += 4; end = at + size; dots = []
        while at < end:
            head, = struct.unpack_from('<H', data, at); at += 2; kind, n = head >> 14, head & 0x3FFF
            if kind == 0:
                dots += [('keep',)] * n
            elif kind == 1:
                dots += [('paint', paint[data[at]])] * n; at += 1
            else:
                x, y = struct.unpack_from('<HH', data, at); at += 4; dots += [('copy', x + i, y) for i in range(n)]
        assert at == end and len(dots) == w * h, (at, end, len(dots))
        out.append(((sw, sh), place, (w, h), known, dots, effect))
    assert at == len(data)
    return out


class Folder(unittest.TestCase):
    """직접 만든 표와 그림. 가로 6, 세로 2인 네모 하나"""

    def setUp(self):
        t = tempfile.TemporaryDirectory(); self.addCleanup(t.cleanup); self.dir = Path(t.name)
        self.write('sign\ttext\t60x40\t10,20 30,20\t6x2\t\t0000beef 12345678\tmap\t大\t큰\tBIG\t\n')
        self.layer('ko', 'sign', '큰', {(1, 0): RED, (2, 0): RED, (5, 1): BLACK}); self.layer('en', 'sign', 'BIG', {})
        self.base('sign', {(3, 0): (1, 1), (4, 0): (2, 1), (5, 0): (4, 1), (0, 1): (0, 0)})

    def write(self, *lines):
        (self.dir / 'pictures.tsv').write_text(HEAD + ''.join(lines), encoding='utf-8')

    def layer(self, lang, name, title, dots, size=(6, 2)):
        im = Image.new('RGBA', size)
        for at, colour in dots.items():
            im.putpixel(at, (*colour, 255))
        pictures.save_layer(im, title, lang, name, self.dir)

    def base(self, name, sources, size=(6, 2)):
        pictures.save_base(size, sources, name, self.dir)

    def regions(self, rows=()):
        return pictures.load(self.dir / 'pictures.tsv', rows)

    def problems(self, rows=()):
        return pictures.problems(self.regions(rows), self.dir)


class Table(Folder):
    def test_a_line_is_one_square_of_a_big_picture(self):
        r, = self.regions()
        self.assertEqual((r.id, r.kind, r.sheet, r.at, r.size, r.sums, r.base), ('sign', 'text', (60, 40), [(10, 20), (30, 20)], (6, 2), [0xBEEF, 0x12345678], 'map'))
        self.assertEqual(r.texts, {'ja': '大', 'ko': '큰', 'en': 'BIG'}); self.assertIsNone(r.letters)

    def test_empty_texts_come_from_the_strings(self):
        self.write('sign\ttext\t60x40\t10,20\t6x2\t\t0000beef\tmap\t大\t\tBIG\t\n')
        self.assertEqual(self.regions([row('大', '커다란', en='LARGE'), row('小', '작은')])[0].texts, {'ja': '大', 'ko': '커다란', 'en': 'BIG'})
        self.assertEqual(self.regions([row('小', '작은')])[0].texts['ko'], '')

    def test_good_table_has_no_problems(self):
        self.assertEqual(self.problems(), [])

    def test_text_changed_without_drawing_again(self):
        self.layer('ko', 'sign', '작은', {})
        self.assertEqual(self.problems(), ['sign: ko 그림에는 「작은」이라고 적혀 있는데 표에는 「큰」이다'])

    def test_builds_only_when_table_and_pictures_agree(self):
        files = pictures.build(self.dir / 'pictures.tsv', self.dir, ())
        self.assertEqual(files, {f'{lang}.pic': pictures.encode(self.regions(), lang, self.dir) for lang in ('ko', 'en')})
        self.layer('ko', 'sign', '작은', {})
        with self.assertRaises(SystemExit) as stop:
            pictures.build(self.dir / 'pictures.tsv', self.dir, ())
        self.assertIn('작은', str(stop.exception))

    def test_missing_things(self):
        self.write('sign\ttext\t60x40\t10,20\t6x2\t\t0000beef\tmap\t大\t큰\t\t\n', 'other\ttext\t60x40\t0,0\t6x2\t\t1\tmap\t小\t작은\tSMALL\t\n')
        self.assertEqual(self.problems(), ['sign: en 글이 없다', 'other: 바탕 그림이 없다', 'other: ko 그림이 없다', 'other: en 그림이 없다'])

    def test_wrong_sizes_and_places(self):
        self.write('sign\ttext\t60x40\t10,20 55,20\t6x2\t\t0000beef\tmap\t大\t큰\tBIG\t\n', 'twin\ttext\t60x40\t12,21\t6x2\t\t1\tempty\t大\t큰\tBIG\t\n')
        self.layer('ko', 'twin', '큰', {}, (5, 2)); self.layer('en', 'twin', 'BIG', {})
        self.assertEqual(self.problems(), ['sign: (55, 20)이 그림 밖으로 나간다', 'twin: sign과 겹친다', 'twin: ko 그림의 크기가 (5, 2)인데 네모는 (6, 2)다'])

    def test_voices_follow_the_sound_effects_where_those_are_translated(self):
        """말풍선의 외침. 효과음을 옮기지 않은 언어에서는 글처럼 늘 나온다"""
        self.write('sign\tvoice\t60x40\t10,20\t6x2\t\t0000beef\tmap\t大\t큰\tBIG\t\n', 'fx-boom\teffect\t60x40\t0,0\t6x2\t1,0 3x2\t1\tempty\tドーン\t쿵\t\t\n')
        self.layer('ko', 'fx-boom', '쿵', {(0, 0): RED}); self.assertEqual(self.problems(), [])
        self.assertEqual([[effect for *_, effect in read_pic(pictures.encode(self.regions(), lang, self.dir))] for lang in ('ko', 'en')], [[1, 1], [0]])
        self.write('sign\tvoice\t60x40\t10,20\t6x2\t\t0000beef\tmap\t大\t\tBIG\t\n'); self.assertEqual(self.problems(), ['sign: ko 글이 없다'])

    def test_two_pictures_of_one_size_may_differ_at_the_same_place(self):
        """크기가 같은 두 그림이 같은 자리에 다른 글자를 담고 있으면 내용으로 가려진다"""
        twin = 'twin\ttext\t60x40\t10,20\t6x2\t\t{}\tempty\t大\t큰\tBIG\t\n'
        self.layer('ko', 'twin', '큰', {}); self.layer('en', 'twin', 'BIG', {})
        self.write('sign\ttext\t60x40\t10,20\t6x2\t\t0000beef\tmap\t大\t큰\tBIG\t\n', twin.format('1')); self.assertEqual(self.problems(), [])
        self.write('sign\ttext\t60x40\t10,20\t6x2\t\t0000beef\tmap\t大\t큰\tBIG\t\n', twin.format('1 0000beef')); self.assertEqual(self.problems(), ['twin: sign과 겹친다'])

    def test_erased_dots_come_from_dots_that_stay(self):
        self.base('sign', {(3, 0): (6, 1)}); self.assertEqual(self.problems(), ['sign: 바탕 (3, 0)이 네모 밖에서 가져온다'])
        self.base('sign', {(3, 0): (4, 0), (4, 0): (0, 0)}); self.assertEqual(self.problems(), ['sign: 바탕 (3, 0)이 지워지는 점에서 가져온다'])


class Effects(Folder):
    """효과음. 옮기지 않은 언어에서는 원래 그림이 나오고, 옮긴 언어에서는 플레이어가 고른다"""

    def setUp(self):
        super().setUp()
        self.write('sign\ttext\t60x40\t10,20\t6x2\t\t0000beef\tmap\t大\t큰\tBIG\t\n', 'fx-boom\teffect\t60x40\t0,0\t6x2\t1,0 3x2\t1\t2,2,2\tドーン\t쿵\t\t\n')
        self.layer('ko', 'fx-boom', '쿵', {(1, 0): RED})

    def test_a_language_may_leave_them_as_they_are(self):
        self.assertEqual(self.problems(), [])
        self.assertEqual([[effect for *_, effect in read_pic(pictures.encode(self.regions(), lang, self.dir))] for lang in ('ko', 'en')], [[0, 1], [0]])

    def test_one_that_is_left_as_it_is_shows_the_original(self):
        original = Image.new('RGB', (6, 2), (9, 9, 9))
        self.assertEqual(pictures.compose(original, self.regions()[1], 'en', self.dir).tobytes(), original.tobytes())

    def test_a_text_may_not(self):
        self.write('sign\ttext\t60x40\t10,20\t6x2\t\t0000beef\tmap\t大\t큰\t\t\n'); self.assertEqual(self.problems(), ['sign: en 글이 없다'])

    def test_empty_ones_do_not_come_from_the_strings(self):
        self.assertEqual(self.regions([row('ドーン', '쿠웅', en='BOOM')])[1].texts, {'ja': 'ドーン', 'ko': '쿵', 'en': ''})

    def test_letters_are_where_the_original_ones_are(self):
        """원래 글자보다 크거나 자리가 다르면 게임에서 인물이나 다른 글자를 가린다. 두 점까지는 봐준다"""
        line = 'fx-boom\teffect\t60x40\t0,0\t20x8\t{}\t1\tempty\tドーン\t쿵\t\t\n'; self.write(line.format('6,3 5x2'))
        self.assertEqual(self.regions()[0].letters, (6, 3, 5, 2))
        for corners, wrong in ((((6, 3), (10, 4)), []), (((4, 1), (12, 6)), []), (((3, 3), (10, 4)), [(3, 3, 8, 2)]), (((6, 3), (10, 7)), [(6, 3, 5, 5)])):
            self.layer('ko', 'fx-boom', '쿵', dict.fromkeys(corners, RED), (20, 8))
            self.assertEqual(self.problems(), [f'fx-boom: ko 글자가 원래 글자의 자리(6,3 5x2)를 벗어난다 ({x},{y} {w}x{h})' for x, y, w, h in wrong])
        self.write(line.format('')); self.assertEqual(self.problems(), ['fx-boom: letters에 원래 글자의 자리를 적는다'])

    def test_a_picture_without_a_text(self):
        self.layer('en', 'fx-boom', 'BOOM', {}); self.assertEqual(self.problems(), ['fx-boom: en 그림이 있는데 표에는 글이 없다'])

    def test_background_can_be_a_colour(self):
        """게임이 (2, 2, 2)를 투명하게 그리는 그림도 있다"""
        ground = (2, 2, 2); dots = read_pic(pictures.encode(self.regions(), 'ko', self.dir))[1][4]
        self.assertEqual([d[1] for d in dots], [ground, RED] + [ground] * 10)
        shown = pictures.compose(Image.new('RGB', (6, 2), (9, 9, 9)), self.regions()[1], 'ko', self.dir)
        self.assertEqual([shown.getpixel((x, 0)) for x in range(3)], [ground, RED, ground])

    def test_unknown_words_in_the_table(self):
        self.write('sign\tsound\t60x40\t10,20\t6x2\t\t0000beef\tmap\t大\t큰\tBIG\t\n', 'fx-boom\teffect\t60x40\t0,0\t6x2\t1,0 3x2\t1\tclear\tドーン\t쿵\t\t\n')
        self.assertEqual(self.problems(), ["sign: kind는 text, effect, voice 중 하나다 (sound)", "fx-boom: base는 empty, map이나 색이다 (clear)"])


class Pic(Folder):
    def test_file_says_what_to_do_with_every_dot(self):
        (sheet, places, size, sums, dots, _), = read_pic(pictures.encode(self.regions(), 'ko', self.dir))
        self.assertEqual((sheet, places, size, sums), ((60, 40), [(10, 20), (30, 20)], (6, 2), [0xBEEF, 0x12345678]))
        self.assertEqual(dots, [('keep',), ('paint', RED), ('paint', RED), ('copy', 1, 1), ('copy', 2, 1), ('copy', 4, 1),
                                ('copy', 0, 0), ('keep',), ('keep',), ('keep',), ('keep',), ('paint', BLACK)])

    def test_empty_base_is_transparent_everywhere(self):
        self.write('sign\ttext\t60x40\t10,20\t6x2\t\t0000beef\tempty\t大\t큰\tBIG\t\n')
        dots = read_pic(pictures.encode(self.regions(), 'ko', self.dir))[0][4]
        self.assertEqual([d[1] for d in dots], [BLACK, RED, RED] + [BLACK] * 9)

    def test_background_can_have_dots_of_its_own_colour(self):
        """말풍선에 두른 선처럼 원래 그림에 없던 점. 글자는 그 위에 온다"""
        self.base('sign', {(1, 0): (9, 9, 9), (3, 0): (1, 1), (4, 0): (9, 9, 9)}); self.assertEqual(self.problems(), [])
        dots = read_pic(pictures.encode(self.regions(), 'ko', self.dir))[0][4]
        self.assertEqual(dots[:6], [('keep',), ('paint', RED), ('paint', RED), ('copy', 1, 1), ('paint', (9, 9, 9)), ('keep',)])
        shown = pictures.compose(Image.new('RGB', (6, 2), (5, 5, 5)), self.regions()[0], 'ko', self.dir)
        self.assertEqual([shown.getpixel((x, 0)) for x in range(6)], [(5, 5, 5), RED, RED, (5, 5, 5), (9, 9, 9), (5, 5, 5)])

    def test_long_stretches_are_split(self):
        self.write('sign\ttext\t600x400\t0,0\t300x200\t\t0000beef\tmap\t大\t큰\tBIG\t\n')
        self.layer('ko', 'sign', '큰', {(299, 199): RED}, (300, 200)); self.base('sign', {}, (300, 200))
        dots = read_pic(pictures.encode(self.regions(), 'ko', self.dir))[0][4]
        self.assertEqual((dots.count(('keep',)), dots[-1]), (300 * 200 - 1, ('paint', RED)))

    def test_compose_makes_the_picture_the_game_will_show(self):
        original = Image.new('RGB', (6, 2))
        original.putdata([(10 * i, 1, 1) for i in range(12)])
        r, = self.regions(); shown = pictures.compose(original, r, 'ko', self.dir)
        self.assertEqual([shown.getpixel((x, 0)) for x in range(6)], [(0, 1, 1), RED, RED, (70, 1, 1), (80, 1, 1), (100, 1, 1)])
        self.assertEqual([shown.getpixel((x, 1)) for x in range(6)], [(0, 1, 1), (70, 1, 1), (80, 1, 1), (90, 1, 1), (100, 1, 1), BLACK])

    def test_sum_is_of_the_red_green_and_blue_of_the_dots(self):
        im = Image.new('RGB', (2, 1)); im.putdata([(1, 2, 3), (4, 5, 6)])
        self.assertEqual(pictures.picture_sum(im), zlib.crc32(bytes([1, 2, 3, 4, 5, 6])))



class Balloon(unittest.TestCase):
    """말풍선: 원래 글자를 지울 점, 두르는 선"""
    INK, PAPER = (1, 0, 1), (255, 255, 255)

    def square(self, *rows):
        """'.'은 투명, '#'은 글자와 선, 'o'는 말풍선"""
        im = Image.new('RGB', (len(rows[0]), len(rows)))
        for y, row in enumerate(rows):
            for x, dot in enumerate(row):
                im.putpixel((x, y), {'.': BLACK, '#': self.INK, 'o': self.PAPER}[dot])
        return im

    def rows(self, size, dots):
        names = {BLACK: '.', self.INK: '#', self.PAPER: 'o'}; return [''.join(names[dots.get((x, y), BLACK)] for x in range(size[0])) for y in range(size[1])]

    def test_the_line_around_a_balloon_stays(self):
        """말풍선의 테두리는 글자와 색이 같다"""
        im = self.square('..#####.', '.#ooooo#', '#oo#ooo#', '#ooo##o#', '.#ooooo#', '..#o###.', '...#....')
        self.assertEqual(erase.written(im, {self.INK}), {(3, 2), (4, 3), (5, 3)})

    def test_a_balloon_without_a_line_gets_one(self):
        """바로 바깥의 점에 두른다. 네모의 가장자리에 닿은 곳에서는 그 점이 선이 된다"""
        im = self.square('....o...', '...ooo..', '.oo##oo.', '..ooooo.', '...oo...', '........')
        recipe = erase.lined(erase.Recipe(lambda im: erase.painted(im, {self.INK}, (0, 0, 8, 6)), erase.nearest), self.INK); sources = recipe.fill(im, recipe.holes(im))
        self.assertEqual({at: im.getpixel(what) for at, what in sources.items() if len(what) == 2}, {(3, 2): self.PAPER, (4, 2): self.PAPER})
        self.assertEqual(self.rows(im.size, {at: what for at, what in sources.items() if len(what) == 3}), ['...###..', '.##...#.', '#......#', '.#.....#', '..#..##.', '...##...'])

    def test_the_line_makes_room_for_the_letters(self):
        """글자와 선 사이에는 흰 점이 하나는 있다. 글자가 선에 닿거나 걸치면 선이 밖으로 물러난다"""
        line = {(x, y) for y, row in enumerate(['..........', '..######..', '.#......#.', '.#......#.', '..######..']) for x, dot in enumerate(row) if dot == '#'}
        letters = Image.new('RGBA', (10, 7))
        for at in ((6, 2), (3, 3), (3, 4)):
            letters.putpixel(at, (*self.INK, 255))
        self.assertEqual(self.rows((10, 7), dict.fromkeys(line, self.INK) | pictures.dots(lettering.roomy(letters, line, self.INK, self.PAPER))),
                         ['.....###..', '..###ooo#.', '.#....#.#.', '.#.#....#.', '.#o#o###..', '.#ooo#....', '..###.....'])
        self.assertEqual(lettering.roomy(letters, {(0, 0)}, self.INK, self.PAPER).tobytes(), letters.tobytes())


class Shipped(unittest.TestCase):
    """저장소의 표와 그림"""

    def setUp(self):
        self.regions = pictures.load()

    def test_every_square_is_drawn(self):
        self.assertEqual(pictures.problems(self.regions), [])
        self.assertGreater(len([r for r in self.regions if r.kind != 'effect']), 40); self.assertEqual({r.kind for r in self.regions if r.id.startswith('shout-')}, {'voice'})

    def test_sound_effects_have_a_korean_version_and_no_english_one(self):
        effects = [r for r in self.regions if r.kind == 'effect']
        self.assertGreater(len(effects), 50); self.assertEqual([r.id for r in effects if not r.texts['ko'] or r.texts['en']], [])

    def test_sound_effects_are_as_large_as_the_original_ones(self):
        """더 크면 problems()가 잡는다. 작아 보이지도 않아야 한다"""
        small = []
        for r in (r for r in self.regions if r.kind == 'effect'):
            *_, w, h = pictures.extent(pictures.layer(r, 'ko')); small += [(r.id, (w, h), r.letters[2:])] if w * h < .8 * r.letters[2] * r.letters[3] else []
        self.assertEqual(small, [])

    def test_names_of_places_are_those_of_the_strings(self):
        """던전 이름을 여기에만 따로 적어 두면 표를 고칠 때 어긋난다"""
        words = {r.ja: r for r in pictures.tsv.load()}
        head, *lines = [line.split('\t') for line in pictures.TABLE.read_text(encoding='utf-8').splitlines()]
        col = {name: i for i, name in enumerate(head)}; twice = [c for c in lines if c[col['ja']] in words]
        self.assertEqual([c[0] for c in twice if c[col['kind']] == 'text' and (c[col['ko']] or c[col['en']])], [])
        self.assertEqual([c[0] for c in twice if c[col['kind']] == 'effect' and c[col['ko']] != words[c[col['ja']]].ko], [])

    def test_letters_do_not_touch_the_edge_of_the_square(self):
        """가장자리에 닿으면 잘린 글자로 보인다. 효과음은 글자를 두른 테두리만 닿을 수 있다"""
        for r in self.regions:
            for lang in (lang for lang in pictures.tsv.LANGS if r.texts[lang]):
                w, h = r.size; at = pictures.layer(r, lang); self.assertTrue(at, (r.id, lang)); rim = set()
                if r.kind == 'effect' and len(set(at.values())) > 1:
                    rim = {at[q] for x, y in at for q in [(x, y)] if any(0 <= x + a < w and 0 <= y + b < h and (x + a, y + b) not in at for a, b in ((0, 1), (1, 0), (0, -1), (-1, 0)))}
                    self.assertEqual(len(rim), 1, (r.id, '테두리가 끊겼다', rim))
                self.assertEqual([q for q in at if (q[0] in (0, w - 1) or q[1] in (0, h - 1)) and at[q] not in rim][:3], [], (r.id, lang))


if __name__ == '__main__':
    unittest.main()
