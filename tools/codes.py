"""한글 코드표와 글자 변환. 로더의 codes.c와 같은 규칙이다."""
from devenv import ROOT

PATH = ROOT / 'translations' / 'codes.tsv'
# 모양이 같은데 일본어 코드(932)에 없는 기호 → 있는 기호
SIMILAR = {'·': '・', '‧': '・', '〜': '～', '—': '―', '−': '－', '–': '－', '‖': '∥', '\u00a0': ' '}


class Unencodable(ValueError):
    def __init__(self, char):
        super().__init__(f'게임에서 쓸 수 없는 글자: {char!r}')
        self.char = char


def _load():
    rows = (s.split('\t') for s in PATH.read_text(encoding='utf-8').splitlines() if s and not s.startswith('#'))
    return {ch: bytes.fromhex(code) for ch, code in rows}


TABLE = _load()
_HANGUL = {v: k for k, v in TABLE.items()}


def encode(text):
    """유니코드 → 게임이 쓰는 바이트"""
    out = bytearray()
    for ch in text:
        ch = SIMILAR.get(ch, ch)
        if ch in TABLE:
            out += TABLE[ch]
            continue
        try:
            b = ch.encode('cp932')
        except UnicodeEncodeError:
            raise Unencodable(ch) from None
        if b in _HANGUL or b[0] >= 0xf0:   # 한글 코드로 빌려 쓴 자리
            raise Unencodable(ch)
        out += b
    return bytes(out)


def decode(data):
    """게임이 쓰는 바이트 → 유니코드"""
    out, i = [], 0
    while i < len(data):
        n = 2 if 0x81 <= data[i] <= 0x9f or 0xe0 <= data[i] <= 0xfc else 1
        b = bytes(data[i:i + n]); i += n
        out.append(_HANGUL.get(b) or b.decode('cp932'))
    return ''.join(out)
