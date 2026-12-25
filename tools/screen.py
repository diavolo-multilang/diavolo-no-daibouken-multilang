"""글이 화면의 제자리에 들어가는지 잰다.
translations/screen.tsv  문장마다 그려지는 자리: 글꼴과, 상자 끝까지 남은 폭(픽셀)
tools/widths.tsv         글꼴마다 글자의 폭. 한글은 모두 '가'와, 표에 없는 글자는 모두 '漢'과 폭이 같다
글꼴 번호는 게임이 글꼴을 만드는 순서다.   python tools/screen.py   Windows의 글꼴로 widths.tsv를 다시 만든다"""
import ctypes as C
import sys
from functools import lru_cache
from typing import NamedTuple

from devenv import ROOT

PLACES, WIDTHS = ROOT / 'translations' / 'screen.tsv', ROOT / 'tools' / 'widths.tsv'
SAME = {4: 3, 6: 5}                    # 테두리만 다른 글꼴
FONTS = {1: ('ＭＳ Ｐゴシック', 12, 1000), 2: ('ＭＳ Ｐゴシック', 14, 1000), 3: ('ＭＳ Ｐゴシック', 16, 1000), 5: ('ＭＳ Ｐゴシック', 18, 1000),
         7: ('ＭＳ Ｐゴシック', 20, 1000), 11: ('ＭＳ ゴシック', 12, 100), 12: ('ＭＳ ゴシック', 14, 1000), 13: ('ＭＳ ゴシック', 16, 1000),
         14: ('ＭＳ ゴシック', 18, 1000), 15: ('MS UI Gothic', 12, 100)}


class Place(NamedTuple):
    name: str
    font: int
    room: int


@lru_cache
def places():
    """문장의 id → 그 문장이 그려지는 자리들. 한 글꼴로 여러 곳에 나오면 가장 좁은 곳만 적혀 있다"""
    out = {}
    for line in PLACES.read_text(encoding='utf-8-sig').splitlines()[1:]:
        rid, name, font, room = line.split('\t')
        out.setdefault(rid, []).append(Place(name, int(font), int(room)))
    return out


@lru_cache
def letters():
    """글자 → {글꼴: 폭}"""
    head, *lines = [line.split('\t') for line in WIDTHS.read_text(encoding='utf-8-sig').splitlines()]
    return {chr(int(code, 16)): dict(zip(map(int, head[1:]), map(int, cells))) for code, *cells in lines}


def width(font, text):
    table, font = letters(), SAME.get(font, font)
    return sum(table['가' if '가' <= ch <= '힣' else ch if ch in table else '漢'][font] for ch in text)


def _windows():
    """(메모리 DC, 글꼴을 고르는 함수, 폭을 재는 함수)"""
    from ctypes import wintypes as W
    gdi = C.WinDLL('gdi32')
    gdi.CreateFontW.argtypes, gdi.CreateFontW.restype = [C.c_int] * 5 + [W.DWORD] * 8 + [W.LPCWSTR], C.c_void_p
    gdi.CreateCompatibleDC.argtypes, gdi.CreateCompatibleDC.restype = [C.c_void_p], C.c_void_p
    gdi.SelectObject.argtypes, gdi.SelectObject.restype = [C.c_void_p, C.c_void_p], C.c_void_p
    gdi.GetTextFaceW.argtypes = [C.c_void_p, C.c_int, W.LPWSTR]
    gdi.GetGlyphOutlineW.argtypes, gdi.GetGlyphOutlineW.restype = [C.c_void_p, W.UINT, W.UINT, C.c_void_p, W.DWORD, C.c_void_p, C.c_void_p], W.DWORD
    gdi.AddFontResourceExW.argtypes = [W.LPCWSTR, W.DWORD, C.c_void_p]
    return gdi, gdi.CreateCompatibleDC(None)


def installed():
    gdi, dc = _windows(); name = C.create_unicode_buffer(64)
    gdi.SelectObject(dc, gdi.CreateFontW(16, 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0, 'ＭＳ Ｐゴシック')); gdi.GetTextFaceW(dc, 64, name)
    return name.value in ('ＭＳ Ｐゴシック', 'MS PGothic')


def measure():
    """letters()와 같은 표를 Windows의 글꼴과 로더의 한글 글꼴로 다시 잰다. 게임(DxLib)처럼 GetGlyphOutline이 주는 폭을 쓴다"""
    gdi, dc = _windows(); eye = (C.c_short * 8)(0, 1, 0, 0, 0, 0, 0, 1); size = (C.c_byte * 24)()
    if not gdi.AddFontResourceExW(str(ROOT / 'assets' / 'hangul.otf'), 0x10, None):
        raise OSError('한글 글꼴을 읽지 못했다')
    symbols = ''.join(bytes((0x81, low)).decode('cp932', 'ignore') for low in range(0x40, 0xfd) if low != 0x7f)      # JIS의 기호
    out = {ch: {} for ch in sorted({chr(c) for c in range(32, 127)} | set(symbols) | {'가', '漢'})}
    for font, (face, height, weight) in FONTS.items():
        for hangul in (False, True):
            gdi.SelectObject(dc, gdi.CreateFontW(-height if hangul else height, 0, 0, 0, weight, 0, 0, 0, 129 if hangul else 1, 0, 0, 3, 0 if hangul else 1, 'DiavoHangul' if hangul else face))
            for ch in out:
                if (ch == '가') == hangul:
                    if gdi.GetGlyphOutlineW(dc, ord(ch), 0, size, 0, None, eye) == 0xffffffff:
                        raise OSError(f'폭을 재지 못했다: {ch}')
                    out[ch][font] = C.c_short.from_buffer(size, 16).value       # GLYPHMETRICS.gmCellIncX
    return out


if __name__ == '__main__':
    table = measure()
    WIDTHS.write_bytes(('\n'.join(['글자\t' + '\t'.join(map(str, FONTS))] + [f'{ord(ch):04X}\t' + '\t'.join(map(str, w.values())) for ch, w in table.items()]) + '\n').encode('utf-8'))
    print(f'만듦: {WIDTHS} (글자 {len(table)}개)')
    sys.exit(0)
