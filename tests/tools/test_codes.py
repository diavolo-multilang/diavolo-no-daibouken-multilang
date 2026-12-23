import hashlib
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import codes

# 공개한 뒤에는 바꾸면 안 된다. 이름이 이 코드로 저장되기 때문이다. 글자를 늘릴 때는 표의 뒤에 붙이고, 앞 2350줄은 그대로 둔다.
FROZEN_ROWS, FROZEN_SHA256 = 2350, '2210f4445c741f2f58f484712070a0f1decb940367ca6daa15f9287c97513d76'


class Codes(unittest.TestCase):
    def test_table_covers_ks_x_1001(self):
        wanted = {bytes([a, b]).decode('euc-kr') for a in range(0xb0, 0xc9) for b in range(0xa1, 0xff)}
        self.assertEqual(len(wanted), 2350)
        self.assertEqual(set(codes.TABLE), wanted)

    def test_codes_are_unique_two_byte_characters(self):
        self.assertEqual(len(set(codes.TABLE.values())), len(codes.TABLE))
        for ch, b in codes.TABLE.items():
            self.assertEqual(len(b), 2)
            self.assertTrue(0xe0 <= b[0] <= 0xf9 and 0x40 <= b[1] <= 0xfc and b[1] not in (0x5c, 0x7f), ch)
        self.assertEqual(sum(b[0] >= 0xf0 for b in codes.TABLE.values()), 1870)
        self.assertEqual(codes.TABLE['가'], b'\xf0\x40')

    def test_borrowed_kanji_do_not_break_other_text(self):
        """빌려 쓴 한자는 한국어일 때 한글로 보인다. 번역 표에 없는 글에 나올 만한 한자는 빌리지 않는다"""
        borrowed = {b.decode('cp932') for b in codes.TABLE.values() if b[0] < 0xf0}
        for where, text in (('data.dat 안의 색 이름과 위험한 물건 이름', '橙檜檬檸珀琥苺薇薔蠢駝駱鶯'),
                            ('ASBR 일본어판의 대사', '猾磔綺疵痙'),
                            ('문제 파일, 이름, 채팅에 쓸 만한 말', '完璧 珈琲 炬燵 潰瘍 癇癪 癲癇 皺 禊 祓 竈 緻密 羆 躾 車輌 渡邉 渡邊 鉈 鑢 閾値 強靱 饂飩 鮨 鯱 鯰 鵺 髑髏 麒麟 憂鬱')):
            self.assertEqual(set(text) & borrowed, set(), where)

    def test_table_is_frozen(self):
        rows = list(codes.TABLE.items())[:FROZEN_ROWS]
        self.assertEqual(hashlib.sha256(''.join(k + v.hex() for k, v in rows).encode()).hexdigest(), FROZEN_SHA256)

    def test_round_trip(self):
        for text in ('가힝', '모험 떠나기', '%sの가 abc', 'ｱﾊﾞｯｷｵ', '「가나」…！'):
            self.assertEqual(codes.decode(codes.encode(text)), text)

    def test_similar_symbols_become_the_japanese_one(self):
        self.assertEqual(codes.decode(codes.encode('A·B‧C〜D—E−F')), 'A・B・C～D―E－F')

    def test_refuses_what_the_game_cannot_show(self):
        borrowed = next(b for b in codes.TABLE.values() if b[0] < 0xf0).decode('cp932')
        for text, bad in (('가뷁', '뷁'), ('😀', '😀'), ('é', 'é'), ('\ue000', '\ue000'), (borrowed, borrowed)):
            with self.assertRaises(codes.Unencodable) as e:
                codes.encode(text)
            self.assertEqual(e.exception.char, bad)


if __name__ == '__main__':
    unittest.main()
