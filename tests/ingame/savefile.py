"""저장 파일을 풀어 한글 코드가 들어 있는지 본다"""
import re

from harness import ROOT  # tools를 불러올 수 있게 한다
import codes

# 01.dat은 게임의 메모리 47곳을 그대로 이어 붙인 것이다. 앞쪽 다섯 조각만 1, 4번 조각을 열쇠로 섞어 둔다.
# -10의 크기이고, -03은 30번 조각이 1,200바이트 작다. 그래서 두 버전의 저장 파일은 서로 통하지 않는다(게임은 이것을 알아채지 못한다)
PIECES = [0x330, 4, 4, 0x80, 4, 0x1770, 0x4650, 0x1900, 0xbb8, 4, 4, 4, 4, 0x3ed, 0x3ed, 4, 0xc80, 0xc80, 0xc80, 0xc80, 0x1900, 0x50, 0x7d0,
          0xc80, 0x3200, 0xc80, 0x3200, 0x1770, 0x64, 0x3200, 0x5dc0, 0x14, 0xc80, 0xafc8, 0x64, 0x189c0, 0x190, 0x78, 0x78, 0x7d0, 0xc80, 0x320,
          0x64, 0xec4, 0x78, 0x1388, 0x690]
NAMES = {45: 10, 46: 30}             # 글이 들어 있는 조각과 한 칸의 크기: 미확인 DISC의 색 이름, 위험한 물건의 이름
HANGUL = set(codes.TABLE.values())
DOUBLE = re.compile(rb'(?=([\x81-\x9f\xe0-\xfc][\x40-\x7e\x80-\xfc])([\x81-\x9f\xe0-\xfc][\x40-\x7e\x80-\xfc]))')


def _roll(data, start, step, mix):
    start, step = start.to_bytes(4, 'little'), step.to_bytes(4, 'little')
    return bytes(mix(b, start[i & 3] + (i >> 4) * step[i & 3] & 255) for i, b in enumerate(data))


def unlock(data):
    """01.dat의 조각들"""
    out, at, shorter = [], 0, sum(PIECES) - len(data)
    assert shorter in (0, 1200), f'01.dat의 크기가 다르다: {len(data)}'
    for i, n in enumerate(PIECES):
        n -= shorter * (i == 30); out.append(data[at:at + n]); at += n
    first, second = (int.from_bytes(out[i], 'little') for i in (1, 4))
    out[0] = _roll(out[0], 0xa82bedf8, 0x10dd2399, lambda a, b: a + b & 255)
    for i, key in ((0, first), (3, first), (5, second), (6, first), (7, second)):
        out[i] = _roll(out[i], key, 0x58d2c678, lambda a, b: a ^ b)
    return out


def names(pieces):
    """저장된 이름들"""
    return [codes.decode(t) for i, size in NAMES.items() for at in range(0, len(pieces[i]), size) if (t := pieces[i][at:at + size].split(b'\0')[0])]


def hangul(data):
    """한글 코드가 두 글자 이상 이어진 자리의 수. 숫자가 우연히 한 글자처럼 보이는 일은 있다"""
    return sum(m[1] in HANGUL and m[2] in HANGUL for m in DOUBLE.finditer(data))


def korean_in(folder):
    """폴더의 저장 파일에 남은 한글. 없으면 빈 목록"""
    bad = []
    for path in sorted(folder.glob('0*.dat')):
        data = path.read_bytes(); pieces = unlock(data) if re.fullmatch(r'0[1-3]\.dat', path.name) else [data]
        bad += [f'{path.name}의 {i}번 조각' for i, piece in enumerate(pieces) if hangul(piece)]
        if len(pieces) > 1:
            bad += [f'{path.name}의 이름 {t}' for t in names(pieces) if any('가' <= c <= '힣' or '\ue000' <= c <= '\uf8ff' for c in t)]
    return bad
