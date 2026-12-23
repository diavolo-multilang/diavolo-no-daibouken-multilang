import unittest

from common import row
import export


class Export(unittest.TestCase):
    def test_writes_the_header_then_the_translated_rows(self):
        text = export.build([row('あ\nい', '가\n나'), row('う'), row('白', kind='never'), row('え', en='e')], 'ko', '# language: ko\n# name: 한국어\n')
        self.assertEqual(text, '# language: ko\n# name: 한국어\n\nあ\\nい\t가\\n나\n')

    def test_other_languages_use_their_own_column(self):
        self.assertTrue(export.build([row('え', '에', en='e')], 'en', '# language: en\n').endswith('\nえ\te\n'))

    def test_refuses_a_table_with_errors(self):
        with self.assertRaises(SystemExit):
            export.build([row('あ', '뷁')], 'ko', '# language: ko\n')


if __name__ == '__main__':
    unittest.main()
