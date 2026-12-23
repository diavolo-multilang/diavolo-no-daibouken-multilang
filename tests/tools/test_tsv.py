import tempfile
import unittest
from pathlib import Path

from common import row, tsv


class Table(unittest.TestCase):
    def save_and_load(self, rows):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / 't.tsv'; tsv.save(p, rows)
            return p.read_bytes(), tsv.load(p)

    def test_round_trip(self):
        rows = [row('あ\nい\tう\\え', '가\n나', 9), row('白', kind='never', note='색 비교'), row('  空白  ', ' 공백 '), row('"引用"', '"인용"')]
        data, back = self.save_and_load(rows)
        self.assertEqual(back, rows)
        self.assertEqual(data.count(b'\n'), 1 + len(rows))       # 문장 하나가 한 줄이라 바뀐 곳을 보기 쉽다
        self.assertNotIn(b'\r', data)

    def test_id_is_a_short_hash_of_the_japanese_text(self):
        self.assertEqual(tsv.make_id('冒険に出る'), '00f7a575'); self.assertEqual(len(tsv.make_id('あ')), 8)

    def test_reports_the_line_of_a_broken_row(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / 't.tsv'; tsv.save(p, [row('あ', '가'), row('い', '나')])
            p.write_text(p.read_text(encoding='utf-8') + '세 칸뿐인\t줄\t이다\n', encoding='utf-8')
            with self.assertRaisesRegex(ValueError, '4'):
                tsv.load(p)

    def test_accepts_files_saved_by_windows_editors(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / 't.tsv'; tsv.save(p, [row('あ', '가', 5)])
            p.write_bytes(b'\xef\xbb\xbf' + p.read_bytes().replace(b'\n', b'\r\n'))
            self.assertEqual(tsv.load(p), [row('あ', '가', 5)])


if __name__ == '__main__':
    unittest.main()
