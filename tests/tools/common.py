import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import tsv

STRINGS = ROOT / 'translations' / 'strings.tsv'


def row(ja, ko='', limit=None, kind='text', en='', status='imported', note=''):
    return tsv.Row(tsv.make_id(ja), ja, ko, en, limit, kind, status if ko or en else '', note)
