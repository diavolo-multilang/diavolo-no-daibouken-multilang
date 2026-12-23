"""번역 표(translations/strings.tsv). 일본어 문장 하나가 한 줄이다."""
import hashlib
import re
from typing import NamedTuple

from devenv import ROOT

STRINGS = ROOT / 'translations' / 'strings.tsv'
LANGS = ('ko', 'en')


class Row(NamedTuple):
    id: str                    # 의견을 받을 때 문장을 가리키는 번호
    ja: str
    ko: str = ''
    en: str = ''
    limit: int | None = None   # 들어갈 칸의 바이트 수(끝 표시 포함). 모르면 None
    kind: str = 'text'         # text, push(함수에 넘기는 자리에서만 번역), never(번역 금지)
    status: str = ''           # imported(옮겨 온 그대로), reviewed(사람이 확인함)
    note: str = ''


def make_id(ja):
    return hashlib.sha1(ja.encode('utf-8')).hexdigest()[:8]


def escape(s):
    return s.replace('\\', '\\\\').replace('\n', '\\n').replace('\t', '\\t')


def unescape(s):
    return re.sub(r'\\([nt\\])', lambda m: {'n': '\n', 't': '\t', '\\': '\\'}[m[1]], s)


def load(path=STRINGS):
    rows = []
    lines = path.read_text(encoding='utf-8-sig').splitlines()
    for number, line in enumerate(lines[1:], 2):
        if not line:
            continue
        cells = line.split('\t')
        if len(cells) != len(Row._fields):
            raise ValueError(f'{path.name} {number}번째 줄: 칸이 {len(Row._fields)}개여야 하는데 {len(cells)}개다')
        r = Row(*map(unescape, cells))
        rows.append(r._replace(limit=int(r.limit) if r.limit else None))
    return rows


def save(path, rows):
    out = ['\t'.join(Row._fields)]
    for r in rows:
        out.append('\t'.join(escape(str(c)) if c is not None else '' for c in r))
    path.write_bytes(('\n'.join(out) + '\n').encode('utf-8'))
