import re
import unittest

from common import ROOT


class IssueForms(unittest.TestCase):
    def test_names_are_long_enough_for_github(self):
        """GitHub은 이름이 세 글자보다 짧은 양식을 오류로 보고 띄우지 않는다"""
        names = {p.name: re.search('^name: (.+)$', p.read_text(encoding='utf-8'), re.M)[1] for p in (ROOT / '.github' / 'ISSUE_TEMPLATE').glob('*.yml')}
        self.assertEqual(set(names), {f'{kind}{lang}.yml' for kind in ('bug', 'translation') for lang in ('', '-en', '-ja')})
        self.assertEqual({f: n for f, n in names.items() if len(n) < 3}, {})

    def test_forms_ask_the_same_in_every_language(self):
        """세 언어의 양식은 묻는 항목과 고를 수 있는 게임 버전이 같다"""
        for kind in ('bug', 'translation'):
            texts = [(ROOT / '.github' / 'ISSUE_TEMPLATE' / f'{kind}{lang}.yml').read_text(encoding='utf-8') for lang in ('', '-en', '-ja')]
            for pattern in (r'^  - type: .+\n    id: .+$', r'^        - 0\.16.*$'):
                found = [re.findall(pattern, t, re.M) for t in texts]
                self.assertEqual(found[0], found[1])
                self.assertEqual(found[0], found[2])


if __name__ == '__main__':
    unittest.main()
