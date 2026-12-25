import re
import unittest

from common import ROOT


class IssueForms(unittest.TestCase):
    def test_names_are_long_enough_for_github(self):
        """GitHub은 이름이 세 글자보다 짧은 양식을 오류로 보고 띄우지 않는다"""
        names = {p.name: re.search('^name: (.+)$', p.read_text(encoding='utf-8'), re.M)[1] for p in (ROOT / '.github' / 'ISSUE_TEMPLATE').glob('*.yml')}
        self.assertEqual(set(names), {'bug.yml', 'bug-en.yml', 'translation.yml', 'translation-en.yml'})
        self.assertEqual({f: n for f, n in names.items() if len(n) < 3}, {})


if __name__ == '__main__':
    unittest.main()
